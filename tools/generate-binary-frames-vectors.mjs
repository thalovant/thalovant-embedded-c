#!/usr/bin/env node
/**
 * Generate tests/binary_frames_vectors.h from the shared binary-frames.json.
 *
 * The frames are hivemind-bus-client's own get_bitstring() output, written by
 * the Python SDK's scripts/generate-sdk-conformance.py and vendored unchanged
 * from thalovant-python-sdk contracts/conformance/binary-frames.json (first
 * shipped in v0.13.0, commit b421981). They are the wire a hub puts out, not a
 * frame this library built for itself, so tests/test_binary_payload.c reads
 * each one through thalovant_wire_binary_payload_parse.
 *
 * Each frame's expected payload type comes from its `expected_kind`, named as
 * HiveMindBinaryPayloadType names it (binary-vectors.json `payload_kinds`).
 * Its expected metadata is written in canonical form, so the test compares
 * what it parsed through thalovant_json_canonicalize rather than relying on
 * Python's default separators. A kind or a metadata value this does not know
 * stops the generator: a case added upstream must not go unrun without a word.
 *
 * Run with --check in CI to prove the committed header still matches.
 */
import { readFileSync, writeFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const vectors = JSON.parse(readFileSync(join(root, "tests/fixtures/binary-frames.json"), "utf8"));

const KINDS = { raw_audio: 1, numpy_image: 2, file: 3, stt_transcribe: 4, stt_handle: 5, tts_audio: 6 };

function binType(kind) {
  if (Object.hasOwn(KINDS, kind)) return KINDS[kind];
  const unnamed = /^binary:(\d+)$/.exec(kind);
  if (unnamed && Number(unnamed[1]) <= 15) return Number(unnamed[1]);
  throw new Error(`unknown expected_kind ${kind}`);
}

/* Python's json.dumps(sort_keys=True, separators=(",", ":")) for flat ASCII metadata. */
function canonical(value) {
  if (value === null || typeof value === "boolean") return JSON.stringify(value);
  if (typeof value === "number") {
    if (!Number.isSafeInteger(value)) throw new Error(`metadata number ${value} is not an integer`);
    return String(value);
  }
  if (typeof value === "string") {
    if (!/^[\x20-\x7e]*$/.test(value)) throw new Error(`metadata string ${JSON.stringify(value)} is not printable ASCII`);
    return JSON.stringify(value);
  }
  if (Array.isArray(value)) return `[${value.map(canonical).join(",")}]`;
  const keys = Object.keys(value);
  for (const key of keys) {
    if (!/^[\x20-\x7e]*$/.test(key)) throw new Error(`metadata key ${JSON.stringify(key)} is not printable ASCII`);
  }
  return `{${keys.sort().map((key) => `${JSON.stringify(key)}:${canonical(value[key])}`).join(",")}}`;
}

/* The header's compressed bit, read the way decode_bitstring reads it. */
function compressedBit(bytes) {
  let pos = 0;
  const bit = () => {
    if (pos >= bytes.length * 8) throw new Error("frame ends inside its header");
    const value = (bytes[pos >> 3] >> (7 - (pos & 7))) & 1;
    pos += 1;
    return value;
  };
  while (bit() === 0);
  if (bit() === 1) pos += 8; // versioned: skip the version
  pos += 5; // message type
  return bit();
}

function cBytes(bytes) {
  const lines = [];
  for (let at = 0; at < bytes.length; at += 32) {
    lines.push(`"${[...bytes.subarray(at, at + 32)].map((b) => `\\x${b.toString(16).padStart(2, "0")}`).join("")}"`);
  }
  return lines.length ? lines.join("\n    ") : '""';
}

const caseLines = vectors.cases.map((row) => {
  const frame = Buffer.from(row.frame, "base64");
  const payload = Buffer.from(row.expected_payload, "base64");
  return `  {${JSON.stringify(row.name)}, ${binType(row.expected_kind)}, ${compressedBit(frame) ? "true" : "false"},\n`
    + `   ${JSON.stringify(canonical(row.expected_metadata))},\n`
    + `   ${frame.length}, ${cBytes(frame)},\n`
    + `   ${payload.length}, ${cBytes(payload)}},`;
});
const bus = Buffer.from(vectors.bus_frame, "base64");

const header = `/* Generated from the shared Python binary-frames.json. */
/* Regenerate with tools/generate-binary-frames-vectors.mjs; do not edit. */
#include <stdbool.h>
#include <stddef.h>

/* A BINARY frame from hivemind-bus-client's encoder and what it carries. */
typedef struct {
  const char *name;
  unsigned bin_type;
  bool compressed;
  const char *metadata; /* canonical JSON */
  size_t frame_len;
  const char *frame;
  size_t payload_len;
  const char *payload;
} binary_frame_vector;
static const binary_frame_vector BINARY_FRAME_VECTORS[] = {
${caseLines.join("\n")}
};

/* A binarized BUS frame: JSON, not a BINARY payload message. */
static const size_t BINARY_FRAMES_BUS_LEN = ${bus.length};
static const char BINARY_FRAMES_BUS[] =
    ${cBytes(bus)};
`;

const target = join(root, "tests/binary_frames_vectors.h");
if (process.argv.includes("--check")) {
  if (readFileSync(target, "utf8") !== header) {
    console.error("tests/binary_frames_vectors.h is out of date with the shared vectors; regenerate it.");
    process.exit(1);
  }
  console.log("binary frame vectors match the shared file");
} else {
  writeFileSync(target, header);
  console.log(`wrote ${target}`);
}
