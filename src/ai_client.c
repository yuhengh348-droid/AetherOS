#define _POSIX_C_SOURCE 200809L

#include "aetheros.h"
#include "ai_protocol.h"

#include <ctype.h>
#include <errno.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

#define AI_MAX_HTTP_RESPONSE (512U * 1024U)
#define AI_REQUEST_BUF_SIZE 20480U
#define AI_JSON_BODY_SIZE 16384U
#define AI_REPLY_BUF_SIZE 65536U

static AetherAiConfig g_ai_cfg;
static int g_ai_initialized = 0;

static const char *provider_name(AetherAiProvider provider)
{
    return (provider == AETHEROS_AI_OPENAI) ? "openai" : "ollama";
}

static const char *models_endpoint(AetherAiProvider provider)
{
    return (provider == AETHEROS_AI_OPENAI) ? "/v1/models" : "/api/tags";
}

static const char *chat_endpoint(AetherAiProvider provider)
{
    return (provider == AETHEROS_AI_OPENAI) ? "/v1/chat/completions" : "/api/chat";
}

static int parse_provider_name(const char *s, AetherAiProvider *out)
{
    if (s == NULL || out == NULL) {
        return -1;
    }
    if (strcmp(s, "ollama") == 0) {
        *out = AETHEROS_AI_OLLAMA;
        return 0;
    }
    if (strcmp(s, "openai") == 0) {
        *out = AETHEROS_AI_OPENAI;
        return 0;
    }
    return -1;
}

static int validate_port_str(const char *s)
{
    const char *p = s;
    char *end = NULL;
    long val;

    if (s == NULL || *s == '\0') {
        return -1;
    }
    while (*p != '\0') {
        if (!isdigit((unsigned char)*p)) {
            return -1;
        }
        ++p;
    }
    errno = 0;
    val = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0' || val <= 0 || val > 65535) {
        return -1;
    }
    return 0;
}

static void copy_env_field(const char *env_name, char *dst, size_t dst_sz)
{
    const char *val = getenv(env_name);
    if (val != NULL && val[0] != '\0' && strlen(val) < dst_sz) {
        snprintf(dst, dst_sz, "%s", val);
    }
}

void aetheros_ai_init(void)
{
    const char *provider_env;
    const char *url_env;

    aetheros_ai_config_defaults(&g_ai_cfg);

    provider_env = getenv("AETHEROS_AI_API");
    if (provider_env == NULL) {
        provider_env = getenv("AETHEROS_AI_PROVIDER");
    }
    if (provider_env != NULL) {
        AetherAiProvider parsed;
        if (parse_provider_name(provider_env, &parsed) == 0) {
            g_ai_cfg.provider = parsed;
            if (parsed == AETHEROS_AI_OPENAI) {
                snprintf(g_ai_cfg.port, sizeof(g_ai_cfg.port), "%s", "8080");
            }
        }
    }

    url_env = getenv("AETHEROS_AI_URL");
    if (url_env != NULL && url_env[0] != '\0') {
        char err[128];
        (void)aetheros_ai_parse_url(url_env,
                                    g_ai_cfg.host, sizeof(g_ai_cfg.host),
                                    g_ai_cfg.port, sizeof(g_ai_cfg.port),
                                    g_ai_cfg.base_path, sizeof(g_ai_cfg.base_path),
                                    err, sizeof(err));
    }

    copy_env_field("AETHEROS_AI_HOST", g_ai_cfg.host, sizeof(g_ai_cfg.host));
    {
        const char *port_env = getenv("AETHEROS_AI_PORT");
        if (port_env != NULL && validate_port_str(port_env) == 0
            && strlen(port_env) < sizeof(g_ai_cfg.port)) {
            snprintf(g_ai_cfg.port, sizeof(g_ai_cfg.port), "%s", port_env);
        }
    }
    copy_env_field("AETHEROS_AI_PATH", g_ai_cfg.base_path, sizeof(g_ai_cfg.base_path));
    copy_env_field("AETHEROS_AI_MODEL", g_ai_cfg.model, sizeof(g_ai_cfg.model));

    if (getenv("AETHEROS_AI_API_KEY") != NULL) {
        copy_env_field("AETHEROS_AI_API_KEY", g_ai_cfg.api_key, sizeof(g_ai_cfg.api_key));
    } else {
        copy_env_field("OPENAI_API_KEY", g_ai_cfg.api_key, sizeof(g_ai_cfg.api_key));
    }

    g_ai_initialized = 1;
}

static void ensure_initialized(void)
{
    if (!g_ai_initialized) {
        aetheros_ai_init();
    }
}

static int connect_tcp(const char *host, const char *port, int timeout_sec,
                       char *err, size_t err_sz)
{
    struct addrinfo hints;
    struct addrinfo *res = NULL;
    struct addrinfo *rp;
    int gai_rc;
    int fd = -1;
    int last_errno = 0;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    gai_rc = getaddrinfo(host, port, &hints, &res);
    if (gai_rc != 0) {
        snprintf(err, err_sz, "DNS/address lookup failed: %s", gai_strerror(gai_rc));
        return -1;
    }

    for (rp = res; rp != NULL; rp = rp->ai_next) {
        struct timeval tv;
        fd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
        if (fd < 0) {
            last_errno = errno;
            continue;
        }
        tv.tv_sec = timeout_sec;
        tv.tv_usec = 0;
        (void)setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        (void)setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

        if (connect(fd, rp->ai_addr, rp->ai_addrlen) == 0) {
            break;
        }
        last_errno = errno;
        close(fd);
        fd = -1;
    }

    freeaddrinfo(res);
    if (fd < 0) {
        snprintf(err, err_sz, "Could not connect to %s:%s (%s)",
                 host, port, strerror(last_errno));
    }
    return fd;
}

static int send_all(int fd, const char *data, size_t len)
{
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(fd, data + sent, len - sent, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        sent += (size_t)n;
    }
    return 0;
}

static int http_exchange(const char *method,
                         const char *endpoint,
                         const char *json_body,
                         int timeout_sec,
                         int *http_status,
                         char **resp_body_out,
                         char *err, size_t err_sz)
{
    char *req_buf;
    char *raw_buf = NULL;
    size_t raw_cap = 16384U;
    size_t raw_len = 0;
    int req_len;
    int fd;

    *resp_body_out = NULL;
    *http_status = 0;
    err[0] = '\0';

    req_buf = malloc(AI_REQUEST_BUF_SIZE);
    if (req_buf == NULL) {
        snprintf(err, err_sz, "Out of memory building request.");
        return -1;
    }

    req_len = aetheros_ai_build_http_request(&g_ai_cfg, method, endpoint,
                                             json_body, req_buf, AI_REQUEST_BUF_SIZE);
    if (req_len < 0) {
        free(req_buf);
        snprintf(err, err_sz, "Request exceeded buffer size.");
        return -1;
    }

    fd = connect_tcp(g_ai_cfg.host, g_ai_cfg.port, timeout_sec, err, err_sz);
    if (fd < 0) {
        free(req_buf);
        return -1;
    }

    if (send_all(fd, req_buf, (size_t)req_len) != 0) {
        snprintf(err, err_sz, "Failed sending HTTP request: %s", strerror(errno));
        close(fd);
        free(req_buf);
        return -1;
    }
    free(req_buf);

    raw_buf = malloc(raw_cap);
    if (raw_buf == NULL) {
        close(fd);
        snprintf(err, err_sz, "Out of memory reading response.");
        return -1;
    }

    for (;;) {
        ssize_t n;
        if (raw_cap - 1U - raw_len < 4096U) {
            size_t next_cap = raw_cap * 2U;
            char *grown;
            if (next_cap > AI_MAX_HTTP_RESPONSE) {
                next_cap = AI_MAX_HTTP_RESPONSE;
            }
            if (next_cap <= raw_cap) {
                break;
            }
            grown = realloc(raw_buf, next_cap);
            if (grown == NULL) {
                free(raw_buf);
                close(fd);
                snprintf(err, err_sz, "Out of memory growing response buffer.");
                return -1;
            }
            raw_buf = grown;
            raw_cap = next_cap;
        }

        n = recv(fd, raw_buf + raw_len, raw_cap - 1U - raw_len, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            snprintf(err, err_sz, "Failed reading HTTP response: %s", strerror(errno));
            free(raw_buf);
            close(fd);
            return -1;
        }
        if (n == 0) {
            break;
        }
        raw_len += (size_t)n;
    }
    close(fd);
    raw_buf[raw_len] = '\0';

    {
        size_t body_sz = raw_len + 1U;
        char *body_buf;
        if (body_sz < 1024U) {
            body_sz = 1024U;
        }
        body_buf = malloc(body_sz);
        if (body_buf == NULL) {
            free(raw_buf);
            snprintf(err, err_sz, "Out of memory allocating response body.");
            return -1;
        }
        if (aetheros_ai_parse_http_response(raw_buf, raw_len, http_status,
                                            body_buf, body_sz) != 0) {
            free(body_buf);
            free(raw_buf);
            snprintf(err, err_sz, "Invalid HTTP response from server.");
            return -1;
        }
        free(raw_buf);
        *resp_body_out = body_buf;
    }

    return 0;
}

int aetheros_ai_is_reachable(void)
{
    int status = 0;
    char *body = NULL;
    char err[256];

    ensure_initialized();
    if (http_exchange("GET", models_endpoint(g_ai_cfg.provider), NULL, 2,
                      &status, &body, err, sizeof(err)) != 0) {
        return 0;
    }
    free(body);
    return (status >= 200 && status < 300);
}

static void print_config_summary(void)
{
    printf("Provider:  %s\n", provider_name(g_ai_cfg.provider));
    printf("Endpoint:  http://%s:%s%s\n",
           g_ai_cfg.host, g_ai_cfg.port, g_ai_cfg.base_path);
    printf("Model:     %s\n", g_ai_cfg.model);
    printf("API key:   %s\n", g_ai_cfg.api_key[0] != '\0' ? "set" : "not set");
}

void aetheros_ai_print_status(void)
{
    int status = 0;
    char *body = NULL;
    char err[256];

    ensure_initialized();
    puts("");
    puts("========== AI SERVICE STATUS ==========");
    print_config_summary();

    if (http_exchange("GET", models_endpoint(g_ai_cfg.provider), NULL, 2,
                      &status, &body, err, sizeof(err)) == 0) {
        printf("State:     reachable (HTTP %d)\n", status);
        free(body);
    } else {
        printf("State:     unreachable (%s)\n", err);
    }
    puts("=======================================");
    puts("");
}

static void print_config_usage(void)
{
    puts("Usage:");
    puts("  ai-config                      Show current AI settings");
    puts("  ai-config provider ollama|openai");
    puts("  ai-config url http://HOST:PORT[/PATH]");
    puts("  ai-config host HOST");
    puts("  ai-config port PORT");
    puts("  ai-config path PATH|clear");
    puts("  ai-config model MODEL");
    puts("  ai-config key API_KEY|clear");
}

void aetheros_ai_configure(const char *args)
{
    char key[32];
    const char *p;
    size_t klen = 0;

    ensure_initialized();

    if (args == NULL) {
        args = "";
    }
    while (*args == ' ' || *args == '\t') {
        ++args;
    }

    if (*args == '\0') {
        puts("");
        puts("========== AI CONFIGURATION ===========");
        print_config_summary();
        puts("---------------------------------------");
        print_config_usage();
        puts("=======================================");
        puts("");
        return;
    }

    p = args;
    while (*p != '\0' && *p != ' ' && *p != '\t' && klen + 1 < sizeof(key)) {
        key[klen++] = *p++;
    }
    key[klen] = '\0';
    while (*p == ' ' || *p == '\t') {
        ++p;
    }

    if (*p == '\0') {
        print_config_usage();
        return;
    }

    if (strcmp(key, "provider") == 0) {
        AetherAiProvider parsed;
        if (parse_provider_name(p, &parsed) != 0) {
            puts("Provider must be 'ollama' or 'openai'.");
            return;
        }
        g_ai_cfg.provider = parsed;
        printf("AI provider set to %s.\n", provider_name(parsed));
    } else if (strcmp(key, "url") == 0) {
        char host[256];
        char port[16];
        char base_path[128];
        char err[128];
        if (aetheros_ai_parse_url(p, host, sizeof(host), port, sizeof(port),
                                  base_path, sizeof(base_path), err, sizeof(err)) != 0) {
            printf("Invalid URL: %s\n", err);
            return;
        }
        snprintf(g_ai_cfg.host, sizeof(g_ai_cfg.host), "%s", host);
        snprintf(g_ai_cfg.port, sizeof(g_ai_cfg.port), "%s", port);
        snprintf(g_ai_cfg.base_path, sizeof(g_ai_cfg.base_path), "%s", base_path);
        printf("AI endpoint set to http://%s:%s%s.\n",
               g_ai_cfg.host, g_ai_cfg.port, g_ai_cfg.base_path);
    } else if (strcmp(key, "host") == 0) {
        if (strlen(p) >= sizeof(g_ai_cfg.host)) {
            puts("Host name is too long.");
            return;
        }
        snprintf(g_ai_cfg.host, sizeof(g_ai_cfg.host), "%s", p);
        printf("AI host set to %s.\n", g_ai_cfg.host);
    } else if (strcmp(key, "port") == 0) {
        if (validate_port_str(p) != 0 || strlen(p) >= sizeof(g_ai_cfg.port)) {
            puts("Port must be a number between 1 and 65535.");
            return;
        }
        snprintf(g_ai_cfg.port, sizeof(g_ai_cfg.port), "%s", p);
        printf("AI port set to %s.\n", g_ai_cfg.port);
    } else if (strcmp(key, "path") == 0) {
        if (strcmp(p, "clear") == 0) {
            g_ai_cfg.base_path[0] = '\0';
            puts("AI base path cleared.");
        } else if (p[0] != '/' || strlen(p) >= sizeof(g_ai_cfg.base_path)) {
            puts("Path must start with '/' and be under 128 characters.");
            return;
        } else {
            snprintf(g_ai_cfg.base_path, sizeof(g_ai_cfg.base_path), "%s", p);
            printf("AI base path set to %s.\n", g_ai_cfg.base_path);
        }
    } else if (strcmp(key, "model") == 0) {
        if (strlen(p) >= sizeof(g_ai_cfg.model)) {
            puts("Model name is too long.");
            return;
        }
        snprintf(g_ai_cfg.model, sizeof(g_ai_cfg.model), "%s", p);
        printf("AI model set to %s.\n", g_ai_cfg.model);
    } else if (strcmp(key, "key") == 0) {
        if (strcmp(p, "clear") == 0) {
            g_ai_cfg.api_key[0] = '\0';
            puts("AI API key cleared.");
        } else if (strlen(p) >= sizeof(g_ai_cfg.api_key)) {
            puts("API key is too long.");
            return;
        } else {
            snprintf(g_ai_cfg.api_key, sizeof(g_ai_cfg.api_key), "%s", p);
            puts("AI API key updated.");
        }
    } else {
        print_config_usage();
    }
}

void aetheros_ai_list_models(void)
{
    int status = 0;
    char *body = NULL;
    char err[256];
    char models[64][128];
    int count;
    int i;

    ensure_initialized();
    if (http_exchange("GET", models_endpoint(g_ai_cfg.provider), NULL, 5,
                      &status, &body, err, sizeof(err)) != 0) {
        printf("Unable to query models: %s\n", err);
        return;
    }

    if (status < 200 || status >= 300) {
        char api_err[512];
        if (aetheros_ai_extract_reply(g_ai_cfg.provider, body, api_err, sizeof(api_err)) == -2) {
            printf("AI service error (HTTP %d): %s\n", status, api_err);
        } else {
            printf("AI service returned HTTP %d.\n", status);
        }
        free(body);
        return;
    }

    count = aetheros_ai_extract_models(g_ai_cfg.provider, body, models, 64);
    free(body);

    puts("");
    puts("========== AVAILABLE AI MODELS ==========");
    if (count == 0) {
        puts("No models reported by endpoint.");
    } else {
        for (i = 0; i < count; ++i) {
            int active = (strcmp(models[i], g_ai_cfg.model) == 0);
            printf("  %s %s\n", active ? "*" : "-", models[i]);
        }
    }
    puts("=========================================");
    puts("");
}

void aetheros_ai_prompt(const char *prompt, int include_system_context)
{
    char system_prompt[2048];
    char *json_body;
    char *resp_body = NULL;
    char *reply;
    char err[256];
    int http_status = 0;
    int rc;

    ensure_initialized();

    if (prompt == NULL) {
        puts("Prompt cannot be empty.");
        return;
    }
    while (*prompt == ' ' || *prompt == '\t') {
        ++prompt;
    }
    if (*prompt == '\0') {
        puts(include_system_context ? "Usage: ai-sys PROMPT" : "Usage: ai PROMPT");
        return;
    }

    if (include_system_context) {
        char sys_summary[1200];
        if (aetheros_format_system_summary(sys_summary, sizeof(sys_summary)) != 0) {
            snprintf(sys_summary, sizeof(sys_summary), "%s", "Host telemetry unavailable.");
        }
        snprintf(system_prompt, sizeof(system_prompt),
                 "You are the AI assistant integrated into AetherOS %s, "
                 "a C userspace OS prototype on Linux. Use the following live "
                 "host telemetry when answering concisely:\n\n%s",
                 AETHEROS_VERSION, sys_summary);
    } else {
        snprintf(system_prompt, sizeof(system_prompt),
                 "You are the AI assistant integrated into AetherOS %s, "
                 "an experimental C userspace OS prototype on Linux. "
                 "Give concise, accurate answers.",
                 AETHEROS_VERSION);
    }

    json_body = malloc(AI_JSON_BODY_SIZE);
    if (json_body == NULL) {
        puts("Out of memory preparing AI request.");
        return;
    }

    if (aetheros_ai_build_chat_body(&g_ai_cfg, system_prompt, prompt,
                                    json_body, AI_JSON_BODY_SIZE) != 0) {
        free(json_body);
        puts("Prompt or system context is too large for the request buffer.");
        return;
    }

    printf("Querying %s (%s @ http://%s:%s%s)...\n",
           g_ai_cfg.model, provider_name(g_ai_cfg.provider),
           g_ai_cfg.host, g_ai_cfg.port, g_ai_cfg.base_path);

    if (http_exchange("POST", chat_endpoint(g_ai_cfg.provider), json_body, 60,
                      &http_status, &resp_body, err, sizeof(err)) != 0) {
        free(json_body);
        printf("AI request failed: %s\n", err);
        puts("Use 'ai-status' or 'ai-config' to verify your local or remote AI endpoint.");
        return;
    }
    free(json_body);

    reply = malloc(AI_REPLY_BUF_SIZE);
    if (reply == NULL) {
        free(resp_body);
        puts("Out of memory parsing AI reply.");
        return;
    }

    rc = aetheros_ai_extract_reply(g_ai_cfg.provider, resp_body, reply, AI_REPLY_BUF_SIZE);
    if (rc == 0 && http_status >= 200 && http_status < 300) {
        printf("\n%s\n\n", reply);
    } else if (rc == -2) {
        printf("AI service error (HTTP %d): %s\n", http_status, reply);
    } else {
        printf("Unexpected AI response (HTTP %d).\n", http_status);
        if (resp_body[0] != '\0') {
            printf("Raw body (truncated): %.240s\n", resp_body);
        }
    }

    free(reply);
    free(resp_body);
}
