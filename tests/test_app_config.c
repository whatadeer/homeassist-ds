// Host-native tests for source/app_config.c's load/save logic, run against a
// temp file via the path-parameterized app_config_load_path()/
// app_config_save_path() (declared here, not in app_config.h - test-only,
// not part of the app's real API) instead of the real sdmc: card path, which
// only resolves under libctru.
#include <stdio.h>
#include <string.h>

#include "../source/app_config.h"
#include "minitest.h"

int app_config_load_path(const char *path, app_config_t *cfg);
int app_config_save_path(const char *path, const app_config_t *cfg);

#define TEST_PATH "/tmp/ha3ds_test_config.tmp"

static void write_raw(const char *content) {
    FILE *f = fopen(TEST_PATH, "w");
    fwrite(content, 1, strlen(content), f);
    fclose(f);
}

static void test_round_trip(void) {
    remove(TEST_PATH);
    app_config_t cfg = {0};
    strcpy(cfg.base_url, "https://ha.example.com");
    strcpy(cfg.refresh_token, "sometoken");
    cfg.enabled_domains = 0x2A;
    CHECK(app_config_save_path(TEST_PATH, &cfg) == 0);

    app_config_t loaded = {0};
    CHECK(app_config_load_path(TEST_PATH, &loaded) == 0);
    CHECK_STREQ(loaded.base_url, "https://ha.example.com");
    CHECK_STREQ(loaded.refresh_token, "sometoken");
    CHECK(loaded.enabled_domains == 0x2Au);
}

static void test_missing_file_fails(void) {
    remove(TEST_PATH);
    app_config_t cfg;
    CHECK(app_config_load_path(TEST_PATH, &cfg) == -1);
}

static void test_legacy_two_line_config_defaults_all_domains_on(void) {
    write_raw("https://ha.example.com\nsometoken\n");
    app_config_t cfg = {0};
    CHECK(app_config_load_path(TEST_PATH, &cfg) == 0);
    CHECK(cfg.enabled_domains == HA_ALL_DOMAINS_MASK);
}

static void test_corrupt_mask_falls_back_to_all_domains(void) {
    write_raw("https://ha.example.com\nsometoken\nNOTANUMBER\n");
    app_config_t cfg = {0};
    CHECK(app_config_load_path(TEST_PATH, &cfg) == 0);
    CHECK(cfg.enabled_domains == HA_ALL_DOMAINS_MASK);
}

static void test_zero_mask_falls_back_to_all_domains(void) {
    write_raw("https://ha.example.com\nsometoken\n0\n");
    app_config_t cfg = {0};
    CHECK(app_config_load_path(TEST_PATH, &cfg) == 0);
    CHECK(cfg.enabled_domains == HA_ALL_DOMAINS_MASK);
}

static void test_incomplete_config_fails(void) {
    write_raw("\nsometoken\n5\n"); // blank base_url
    app_config_t cfg = {0};
    CHECK(app_config_load_path(TEST_PATH, &cfg) == -1);
}

static void test_crlf_line_endings_trimmed(void) {
    write_raw("https://ha.example.com\r\nsometoken\r\n5\r\n");
    app_config_t cfg = {0};
    CHECK(app_config_load_path(TEST_PATH, &cfg) == 0);
    CHECK_STREQ(cfg.base_url, "https://ha.example.com");
    CHECK_STREQ(cfg.refresh_token, "sometoken");
    CHECK(cfg.enabled_domains == 5u);
}

static void test_save_to_unwritable_path_fails(void) {
    app_config_t cfg = {0};
    strcpy(cfg.base_url, "https://ha.example.com");
    strcpy(cfg.refresh_token, "sometoken");
    cfg.enabled_domains = 1;
    CHECK(app_config_save_path("/nonexistent-dir/ha3ds.cfg", &cfg) == -1);
}

static void test_missing_refresh_token_fails(void) {
    write_raw("https://ha.example.com\n\n5\n"); // blank refresh token
    app_config_t cfg = {0};
    CHECK(app_config_load_path(TEST_PATH, &cfg) == -1);
}

static void test_all_domains_mask_round_trips(void) {
    remove(TEST_PATH);
    app_config_t cfg = {0};
    strcpy(cfg.base_url, "http://192.168.1.50:8123");
    strcpy(cfg.refresh_token, "tok");
    cfg.enabled_domains = HA_ALL_DOMAINS_MASK;
    CHECK(app_config_save_path(TEST_PATH, &cfg) == 0);

    app_config_t loaded = {0};
    CHECK(app_config_load_path(TEST_PATH, &loaded) == 0);
    CHECK_STREQ(loaded.base_url, "http://192.168.1.50:8123");
    CHECK(loaded.enabled_domains == HA_ALL_DOMAINS_MASK);
}

static void test_save_overwrites_previous_config(void) {
    write_raw("https://old.example.com\noldtoken\n3\n");
    app_config_t cfg = {0};
    strcpy(cfg.base_url, "https://new.example.com");
    strcpy(cfg.refresh_token, "newtoken");
    cfg.enabled_domains = 1;
    CHECK(app_config_save_path(TEST_PATH, &cfg) == 0);

    app_config_t loaded = {0};
    CHECK(app_config_load_path(TEST_PATH, &loaded) == 0);
    CHECK_STREQ(loaded.base_url, "https://new.example.com");
    CHECK_STREQ(loaded.refresh_token, "newtoken");
    CHECK(loaded.enabled_domains == 1u);
}

int main(void) {
    printf("test_app_config:\n");
    RUN(test_round_trip);
    RUN(test_missing_file_fails);
    RUN(test_legacy_two_line_config_defaults_all_domains_on);
    RUN(test_corrupt_mask_falls_back_to_all_domains);
    RUN(test_zero_mask_falls_back_to_all_domains);
    RUN(test_incomplete_config_fails);
    RUN(test_crlf_line_endings_trimmed);
    RUN(test_save_to_unwritable_path_fails);
    RUN(test_missing_refresh_token_fails);
    RUN(test_all_domains_mask_round_trips);
    RUN(test_save_overwrites_previous_config);
    remove(TEST_PATH);
    printf("%d checks, %d failures\n", mt_checks, mt_failures);
    return mt_failures ? 1 : 0;
}
