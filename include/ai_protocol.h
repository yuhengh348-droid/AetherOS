#ifndef AETHEROS_AI_PROTOCOL_H
#define AETHEROS_AI_PROTOCOL_H

#include <stddef.h>

typedef enum {
    AETHEROS_AI_OLLAMA = 0,
    AETHEROS_AI_OPENAI = 1
} AetherAiProvider;

typedef struct {
    AetherAiProvider provider;
    char host[256];
    char port[16];
    char base_path[128];
    char model[128];
    char api_key[256];
} AetherAiConfig;

void aetheros_ai_config_defaults(AetherAiConfig *cfg);

int aetheros_ai_parse_url(const char *url,
                          char *host, size_t host_sz,
                          char *port, size_t port_sz,
                          char *base_path, size_t path_sz,
                          char *err, size_t err_sz);

int aetheros_ai_json_escape(const char *src, char *dst, size_t dst_sz);

int aetheros_ai_build_chat_body(const AetherAiConfig *cfg,
                                const char *system_prompt,
                                const char *user_prompt,
                                char *out, size_t out_sz);

int aetheros_ai_build_http_request(const AetherAiConfig *cfg,
                                   const char *method,
                                   const char *endpoint_path,
                                   const char *body,
                                   char *out, size_t out_sz);

int aetheros_ai_parse_http_response(const char *raw, size_t raw_len,
                                    int *status_code,
                                    char *body_out, size_t body_out_sz);

int aetheros_ai_extract_json_string(const char *json, const char *key,
                                    char *out, size_t out_sz);

/*
 * Returns:
 *   0  when reply text is extracted into out
 *  -2  when an API error message is extracted into out
 *  -1  on parse failure or insufficient buffer size
 */
int aetheros_ai_extract_reply(AetherAiProvider provider,
                              const char *json,
                              char *out, size_t out_sz);

int aetheros_ai_extract_models(AetherAiProvider provider,
                               const char *json,
                               char (*models)[128],
                               int max_models);

#endif
