#include <stdio.h>

int tlv_test_checks = 0;
int tlv_test_failures = 0;

void tlv_test_noise(void);
void tlv_test_version(void);
void tlv_test_json(void);
void tlv_test_json_canonical(void);
void tlv_test_codec(void);
void tlv_test_crypto(void);
void tlv_test_identity(void);
void tlv_test_topics(void);
void tlv_test_wire(void);
void tlv_test_binary_payload(void);
void tlv_test_ask(void);
void tlv_test_refusal(void);
void tlv_test_no_reply(void);
void tlv_test_intents(void);
void tlv_test_request_helpers(void);
void tlv_test_resend(void);
void tlv_test_wake_check(void);
void tlv_test_audio_codec(void);
void tlv_test_key_verdict(void);
void tlv_test_volume(void);
void tlv_test_transcript(void);

int main(void)
{
    tlv_test_noise();
    tlv_test_version();
    tlv_test_json();
    tlv_test_json_canonical();
    tlv_test_codec();
    tlv_test_crypto();
    tlv_test_identity();
    tlv_test_topics();
    tlv_test_wire();
    tlv_test_binary_payload();
    tlv_test_ask();
    tlv_test_refusal();
    tlv_test_no_reply();
    tlv_test_intents();
    tlv_test_request_helpers();
    tlv_test_resend();
    tlv_test_wake_check();
    tlv_test_audio_codec();
    tlv_test_key_verdict();
    tlv_test_volume();
    tlv_test_transcript();
    printf("%d checks, %d failures\n", tlv_test_checks, tlv_test_failures);
    return tlv_test_failures == 0 ? 0 : 1;
}
