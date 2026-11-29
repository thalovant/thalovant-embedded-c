#!/usr/bin/env node
/**
 * Generate tests/no_reply_vectors.h from the shared no-reply-vectors.json.
 *
 * Each bus case becomes the frames a hub actually sends, carrying the ask's
 * request id, so tests/test_no_reply.c reads them through
 * thalovant_ask_classify. This library builds no query frame, so the query
 * cases are only listed, with the event a client would have to read.
 *
 * A transport or an expected ending this does not know stops the generator: a
 * case added upstream must not go unrun without a word.
 *
 * Run with --check in CI to prove the committed header still matches.
 */
import { readFileSync, writeFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const vectors = JSON.parse(readFileSync(join(root, "tests/fixtures/no-reply-vectors.json"), "utf8"));

const ENDINGS = { reply: "ENDS_REPLY", unanswered: "ENDS_UNANSWERED", no_reply: "ENDS_NO_REPLY", timeout: "ENDS_TIMEOUT" };

for (const row of vectors.cases) {
  if (row.transport !== "bus" && row.transport !== "query") {
    throw new Error(`${row.name}: unknown transport ${row.transport}`);
  }
  if (!Object.hasOwn(ENDINGS, row.expect.kind)) {
    throw new Error(`${row.name}: unknown ending ${row.expect.kind}`);
  }
}

const cString = (value) => JSON.stringify(String(value));
const busFrame = (event) => ({
  msg_type: "bus",
  payload: { type: event.type, data: event.data, context: { request_id: "req-own" } },
});
const queryFrame = (event) => ({ msg_type: "query", payload: busFrame(event), metadata: { query_id: "req-own" } });

const bus = vectors.cases.filter((row) => row.transport === "bus");
const query = vectors.cases.filter((row) => row.transport === "query");
const widest = Math.max(1, ...bus.map((row) => row.events.length));

const busLines = bus.map((row) => {
  const frames = row.events.map((event) => cString(JSON.stringify(busFrame(event))));
  return `    {${cString(row.name)}, ${ENDINGS[row.expect.kind]}, ${cString(row.expect.text ?? "")}, `
    + `${row.events.length}, {${frames.join(", ") || "NULL"}}},`;
});

// Each query event both ways it could reach the classifier: wrapped in the
// query message a hub sends, and as the bare bus frame inside it.
const queryEvents = query.flatMap((row) => row.events);
const queryLines = queryEvents.flatMap((event) => [
  `    ${cString(JSON.stringify(queryFrame(event)))},`,
  `    ${cString(JSON.stringify(busFrame(event)))},`,
]);

const header = `/* Generated from the shared Python no-reply-vectors.json. */
/* Regenerate with tools/generate-no-reply-vectors.mjs; do not edit. */
typedef enum { ENDS_REPLY, ENDS_UNANSWERED, ENDS_NO_REPLY, ENDS_TIMEOUT } ask_ending;

/* A bus case: what arrives, in order, and how the ask has to end. */
typedef struct {
  const char *name;
  ask_ending ending;
  const char *text;
  size_t frames;
  const char *frame[${widest}];
} no_reply_vector;
static const no_reply_vector NO_REPLY_VECTORS[] = {
${busLines.join("\n")}
};

/* The query cases, which this library cannot express, and their events. */
#define NO_REPLY_QUERY_CASES ${query.length}
static const char *const NO_REPLY_QUERY_FRAMES[] = {
${queryLines.join("\n")}
};
`;

const target = join(root, "tests/no_reply_vectors.h");
if (process.argv.includes("--check")) {
  if (readFileSync(target, "utf8") !== header) {
    console.error("tests/no_reply_vectors.h is out of date with the shared vectors; regenerate it.");
    process.exit(1);
  }
  console.log("no-reply vectors match the shared file");
} else {
  writeFileSync(target, header);
  console.log(`wrote ${target}`);
}
