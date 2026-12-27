/* The volume by voice: what the hub asks, and the answer. */
#include <stdio.h>
#include <stdlib.h>

#include "harness.h"
#include "thalovant/volume.h"

static thalovant_volume_message got;

static int parse(const char *frame)
{
    got.kind = THALOVANT_VOLUME_TOGGLE;
    got.percent = 77;
    return thalovant_volume_parse(frame, strlen(frame), &got);
}

static int ask(const char *type, const char *data)
{
    char frame[512];
    int n = snprintf(frame, sizeof(frame),
                     "{\"msg_type\": \"bus\", \"payload\": {\"type\": \"%s\", \"data\": %s, \"context\": {\"session\": {}}}, \"route\": []}",
                     type, data);
    CHECK(n > 0 && n < (int)sizeof(frame));
    return parse(frame);
}

static void kinds(void)
{
    static const struct {
        const char *type;
        thalovant_volume_kind kind;
    } all[] = {{"mycroft.volume.get", THALOVANT_VOLUME_GET},       {"mycroft.volume.mute", THALOVANT_VOLUME_MUTE},
               {"mycroft.volume.unmute", THALOVANT_VOLUME_UNMUTE}, {"mycroft.volume.mute.toggle", THALOVANT_VOLUME_TOGGLE}};
    static const struct {
        const char *type;
        thalovant_volume_kind kind;
    } steps[] = {{"mycroft.volume.increase", THALOVANT_VOLUME_UP}, {"mycroft.volume.decrease", THALOVANT_VOLUME_DOWN}};
    size_t i;
    for (i = 0; i < sizeof(all) / sizeof(all[0]); i++) {
        CHECK_INT_EQ(ask(all[i].type, "{\"percent\": 0.5}"), THALOVANT_OK);
        CHECK(got.kind == all[i].kind && got.percent == -1);
        CHECK_INT_EQ(ask(all[i].type, "null"), THALOVANT_OK);
        CHECK(got.kind == all[i].kind);
    }
    for (i = 0; i < 2; i++) {
        CHECK_INT_EQ(ask(steps[i].type, "{\"percent\": 0.2}"), THALOVANT_OK);
        CHECK(got.kind == steps[i].kind && got.percent == 20);
        /* A step that names no amount is the device's own. */
        CHECK_INT_EQ(ask(steps[i].type, "{}"), THALOVANT_OK);
        CHECK(got.kind == steps[i].kind && got.percent == -1);
        CHECK_INT_EQ(ask(steps[i].type, "{\"percent\": \"a lot\"}"), THALOVANT_OK);
        CHECK(got.kind == steps[i].kind && got.percent == -1);
    }
}

static void levels(void)
{
    static const struct {
        const char *percent;
        int level;
    } cases[] = {{"0.4", 40},   {"0.29", 29}, {"1.0", 100}, {"1", 100},  {"7", 100},   {"1e300", 100}, {"100000000000000000000", 100},
                 {"0", 0},      {"0.0", 0},   {"-1", 0},    {"-0.0", 0}, {"0.004", 0}, {"0.005", 1},   {"5e-1", 50},
                 {"0.995", 100}, {"1.01", 100}};
    static const char *const none[] = {"\"loud\"", "\"0.4\"", "null", "true", "[0.4]", "{}"};
    char data[64], answer[64], number[16];
    size_t i;
    int level;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        snprintf(data, sizeof(data), "{\"percent\": %s}", cases[i].percent);
        CHECK_INT_EQ(ask("mycroft.volume.set", data), THALOVANT_OK);
        CHECK_INT_EQ(got.kind, THALOVANT_VOLUME_SET);
        CHECK_INT_EQ(got.percent, cases[i].level);
    }
    for (i = 0; i < sizeof(none) / sizeof(none[0]); i++) {
        snprintf(data, sizeof(data), "{\"percent\": %s}", none[i]);
        CHECK_INT_EQ(ask("mycroft.volume.set", data), THALOVANT_ERR_INVALID);
        CHECK(got.kind == THALOVANT_VOLUME_NONE && got.percent == -1);
    }
    CHECK_INT_EQ(ask("mycroft.volume.set", "{}"), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(ask("mycroft.volume.set", "null"), THALOVANT_ERR_INVALID);
    /* Every level the device says is the level it reads back. */
    for (level = 0; level <= 100; level++) {
        int n = thalovant_volume_answer(level, false, answer, sizeof(answer));
        CHECK_INT_EQ(n, strlen(answer));
        CHECK_INT_EQ(ask("mycroft.volume.set", answer), THALOVANT_OK);
        CHECK_INT_EQ(got.percent, level);
        snprintf(number, sizeof(number), "%.2f", strtod(answer + strlen("{\"percent\":"), NULL));
        CHECK_INT_EQ(atoi(number) * 100 + atoi(strchr(number, '.') + 1), level);
    }
}

static void answers(void)
{
    char out[64];
    CHECK_INT_EQ(thalovant_volume_answer(40, false, out, sizeof(out)), 29);
    CHECK_STR_EQ(out, "{\"percent\":0.4,\"muted\":false}");
    CHECK(thalovant_volume_answer(5, true, out, sizeof(out)) > 0);
    CHECK_STR_EQ(out, "{\"percent\":0.05,\"muted\":true}");
    CHECK(thalovant_volume_answer(0, true, out, sizeof(out)) > 0);
    CHECK_STR_EQ(out, "{\"percent\":0,\"muted\":true}");
    CHECK(thalovant_volume_answer(250, false, out, sizeof(out)) > 0);
    CHECK_STR_EQ(out, "{\"percent\":1,\"muted\":false}");
    CHECK(thalovant_volume_answer(-4, false, out, sizeof(out)) > 0);
    CHECK_STR_EQ(out, "{\"percent\":0,\"muted\":false}");
    CHECK_INT_EQ(thalovant_volume_answer(40, false, out, 29), THALOVANT_ERR_NOMEM);
    CHECK_INT_EQ(thalovant_volume_answer(40, false, out, 30), 29);
    CHECK_INT_EQ(thalovant_volume_answer(40, false, NULL, 30), THALOVANT_ERR_NOMEM);
}

static void other_frames(void)
{
    CHECK_INT_EQ(ask("mycroft.volume.get.response", "{\"percent\": 0.4}"), THALOVANT_ERR_MISSING);
    CHECK(got.kind == THALOVANT_VOLUME_NONE);
    CHECK_INT_EQ(ask("mycroft.volume.", "{}"), THALOVANT_ERR_MISSING);
    CHECK_INT_EQ(ask("mycroft.volume.muted", "{}"), THALOVANT_ERR_MISSING);
    CHECK_INT_EQ(ask("speak", "{\"utterance\": \"mycroft.volume.mute\"}"), THALOVANT_ERR_MISSING);
    CHECK_INT_EQ(parse("[\"mycroft.volume.mute\"]"), THALOVANT_ERR_MISSING);
    CHECK_INT_EQ(parse("{\"payload\": {\"type\": \"mycroft.volume.mute\"}}"), THALOVANT_ERR_MISSING);
    CHECK_INT_EQ(parse("{\"msg_type\": \"bus\", \"payload\": {\"type\": \"mycroft.volume.mute\"}}"), THALOVANT_OK);
    CHECK_INT_EQ(parse("{\"msg_type\": \"bus\", \"payload\": {\"type\": \"mycroft.volume.mute\""), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(parse("{\"msg_type\": \"bus\"} x"), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(parse(""), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(ask("mycroft.volume.set", "{\"percent\" 0.4}"), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(thalovant_volume_parse(NULL, 0, &got), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_volume_parse("{}", 2, NULL), THALOVANT_ERR_INVALID);
}

void tlv_test_volume(void)
{
    kinds();
    levels();
    answers();
    other_frames();
}
