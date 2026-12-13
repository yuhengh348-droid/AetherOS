#include "ai_protocol.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_url_parsing(void)
{
    char host[256];
    char port[16];
    char path[128];
    char err[128];

    assert(aetheros_ai_parse_url("http://127.0.0.1:11434",
                                 host, sizeof(host),
                                 port, sizeof(port),
                                 path, sizeof(path),
                                 err, sizeof(err)) == 0);
    assert(strcmp(host, "127.0.0.1") == 0);
    assert(strcmp(port, "11434") == 0);
    assert(strcmp(path, "") == 0);

    assert(aetheros_ai_parse_url("http://localhost:8080/proxy/",
                                 host, sizeof(host),
                                 port, sizeof(port),
                                 path, sizeof(path),
                                 err, sizeof(err)) == 0);
    assert(strcmp(host, "localhost") == 0);
    assert(strcmp(port, "8080") == 0);
    assert(strcmp(path, "/proxy") == 0);

    assert(aetheros_ai_parse_url("http://[::1]:11434/api",
                                 host, sizeof(host),
                                 port, sizeof(port),
                                 path, sizeof(path),
                                 err, sizeof(err)) == 0);
    assert(strcmp(host, "::1") == 0);
    assert(strcmp(port, "11434") == 0);
    assert(strcmp(path, "/api") == 0);

    assert(aetheros_ai_parse_url("https://api.example.com",
                                 host, sizeof(host),
                                 port, sizeof(port),
                                 path, sizeof(path),
                                 err, sizeof(err)) == -1);
    assert(strstr(err, "HTTPS") != NULL);
}

static void test_json_escape_and_body(void)
{
    AetherAiConfig cfg;
    char escaped[128];
    char body[512];

    assert(aetheros_ai_json_escape("line1\n\"quoted\"\t\\", escaped, sizeof(escaped)) == 0);
    assert(strcmp(escaped, "line1\\n\\\"quoted\\\"\\t\\\\") == 0);

    aetheros_ai_config_defaults(&cfg);
    assert(aetheros_ai_build_chat_body(&cfg, "sys \"ctx\"", "hi\nthere",
                                       body, sizeof(body)) == 0);
    assert(strstr(body, "\"model\":\"llama3.2\"") != NULL);
    assert(strstr(body, "\"role\":\"system\",\"content\":\"sys \\\"ctx\\\"\"") != NULL);
    assert(strstr(body, "\"role\":\"user\",\"content\":\"hi\\nthere\"") != NULL);
    assert(strstr(body, "\"stream\":false") != NULL);
}

static void test_http_chunked_response(void)
{
    const char *raw =
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: application/json\r\n"
        "Transfer-Encoding: chunked\r\n"
        "\r\n"
        "1b\r\n"
        "{\"message\":{\"content\":\"hi\\n"
        "\r\n"
        "3\r\n"
        "\"}}\r\n"
        "0\r\n"
        "\r\n";
    int status = 0;
    char body[256];
    char reply[128];

    assert(aetheros_ai_parse_http_response(raw, strlen(raw), &status,
                                           body, sizeof(body)) == 0);
    assert(status == 200);
    assert(aetheros_ai_extract_reply(AETHEROS_AI_OLLAMA, body,
                                     reply, sizeof(reply)) == 0);
    assert(strcmp(reply, "hi\n") == 0);
}

static void test_openai_reply_and_error(void)
{
    const char *ok_json =
        "{\"id\":\"chatcmpl-1\",\"choices\":[{\"index\":0,"
        "\"message\":{\"role\":\"assistant\",\"content\":\"Hello\\u0021\\nLine 2\"}}]}";
    const char *err_json =
        "{\"error\":{\"message\":\"model 'foo' not found\",\"type\":\"invalid_request_error\"}}";
    char out[256];

    assert(aetheros_ai_extract_reply(AETHEROS_AI_OPENAI, ok_json, out, sizeof(out)) == 0);
    assert(strcmp(out, "Hello!\nLine 2") == 0);

    assert(aetheros_ai_extract_reply(AETHEROS_AI_OPENAI, err_json, out, sizeof(out)) == -2);
    assert(strcmp(out, "model 'foo' not found") == 0);
}

static void test_extract_models(void)
{
    const char *ollama_tags =
        "{\"models\":[{\"name\":\"llama3.2:latest\",\"details\":{\"family\":\"llama\"}},"
        "{\"name\":\"qwen2.5:7b\"}]}";
    const char *openai_models =
        "{\"object\":\"list\",\"data\":[{\"id\":\"gpt-4o-mini\",\"object\":\"model\"},"
        "{\"id\":\"local-model\",\"object\":\"model\"}]}";
    char models[8][128];
    int count;

    count = aetheros_ai_extract_models(AETHEROS_AI_OLLAMA, ollama_tags, models, 8);
    assert(count == 2);
    assert(strcmp(models[0], "llama3.2:latest") == 0);
    assert(strcmp(models[1], "qwen2.5:7b") == 0);

    count = aetheros_ai_extract_models(AETHEROS_AI_OPENAI, openai_models, models, 8);
    assert(count == 2);
    assert(strcmp(models[0], "gpt-4o-mini") == 0);
    assert(strcmp(models[1], "local-model") == 0);
}

int main(void)
{
    test_url_parsing();
    test_json_escape_and_body();
    test_http_chunked_response();
    test_openai_reply_and_error();
    test_extract_models();
    puts("All AI protocol unit tests passed.");
    return 0;
}
