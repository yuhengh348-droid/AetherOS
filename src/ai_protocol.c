#include "ai_protocol.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int append_str(char *dst, size_t dst_sz, size_t *pos, const char *src)
{
    size_t len = strlen(src);
    if (*pos + len >= dst_sz) {
        return -1;
    }
    memcpy(dst + *pos, src, len);
    *pos += len;
    dst[*pos] = '\0';
    return 0;
}

static int append_char(char *dst, size_t dst_sz, size_t *pos, char c)
{
    if (*pos + 1 >= dst_sz) {
        return -1;
    }
    dst[*pos] = c;
    (*pos)++;
    dst[*pos] = '\0';
    return 0;
}

static int strncasecmp_ascii(const char *a, const char *b, size_t n)
{
    size_t i;
    for (i = 0; i < n; ++i) {
        int ca = tolower((unsigned char)a[i]);
        int cb = tolower((unsigned char)b[i]);
        if (ca != cb) {
            return ca - cb;
        }
        if (ca == '\0') {
            return 0;
        }
    }
    return 0;
}

static const char *skip_ws(const char *p)
{
    while (*p != '\0' && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) {
        ++p;
    }
    return p;
}

void aetheros_ai_config_defaults(AetherAiConfig *cfg)
{
    if (cfg == NULL) {
        return;
    }
    memset(cfg, 0, sizeof(*cfg));
    cfg->provider = AETHEROS_AI_OLLAMA;
    snprintf(cfg->host, sizeof(cfg->host), "%s", "127.0.0.1");
    snprintf(cfg->port, sizeof(cfg->port), "%s", "11434");
    cfg->base_path[0] = '\0';
    snprintf(cfg->model, sizeof(cfg->model), "%s", "llama3.2");
    cfg->api_key[0] = '\0';
}

int aetheros_ai_parse_url(const char *url,
                          char *host, size_t host_sz,
                          char *port, size_t port_sz,
                          char *base_path, size_t path_sz,
                          char *err, size_t err_sz)
{
    const char *p;
    const char *host_start;
    const char *host_end;
    const char *port_start = NULL;
    const char *path_start = NULL;
    size_t host_len;

    if (err != NULL && err_sz > 0) {
        err[0] = '\0';
    }
    if (url == NULL || url[0] == '\0' || host == NULL || port == NULL || base_path == NULL) {
        if (err != NULL && err_sz > 0) {
            snprintf(err, err_sz, "URL cannot be empty.");
        }
        return -1;
    }

    if (strncasecmp_ascii(url, "https://", 8) == 0) {
        if (err != NULL && err_sz > 0) {
            snprintf(err, err_sz,
                     "HTTPS is not built in yet; use http:// or a local TLS proxy.");
        }
        return -1;
    }

    if (strncasecmp_ascii(url, "http://", 7) == 0) {
        p = url + 7;
    } else if (strstr(url, "://") != NULL) {
        if (err != NULL && err_sz > 0) {
            snprintf(err, err_sz, "Unsupported URL scheme; only http:// is supported.");
        }
        return -1;
    } else {
        p = url;
    }

    if (*p == '\0' || *p == '/') {
        if (err != NULL && err_sz > 0) {
            snprintf(err, err_sz, "Missing host in URL.");
        }
        return -1;
    }

    if (*p == '[') {
        host_start = p + 1;
        host_end = strchr(host_start, ']');
        if (host_end == NULL || host_end == host_start) {
            if (err != NULL && err_sz > 0) {
                snprintf(err, err_sz, "Invalid IPv6 host in URL.");
            }
            return -1;
        }
        p = host_end + 1;
        if (*p == ':') {
            port_start = p + 1;
        } else if (*p == '/') {
            path_start = p;
        } else if (*p != '\0') {
            if (err != NULL && err_sz > 0) {
                snprintf(err, err_sz, "Unexpected character after IPv6 host.");
            }
            return -1;
        }
    } else {
        host_start = p;
        while (*p != '\0' && *p != ':' && *p != '/') {
            ++p;
        }
        host_end = p;
        if (*p == ':') {
            port_start = p + 1;
        } else if (*p == '/') {
            path_start = p;
        }
    }

    host_len = (size_t)(host_end - host_start);
    if (host_len == 0 || host_len >= host_sz) {
        if (err != NULL && err_sz > 0) {
            snprintf(err, err_sz, "Host is empty or too long.");
        }
        return -1;
    }
    memcpy(host, host_start, host_len);
    host[host_len] = '\0';

    if (port_start != NULL) {
        const char *pe = port_start;
        long port_num = 0;
        char *endptr = NULL;
        size_t plen;

        while (*pe != '\0' && *pe != '/') {
            if (!isdigit((unsigned char)*pe)) {
                if (err != NULL && err_sz > 0) {
                    snprintf(err, err_sz, "Port must be numeric.");
                }
                return -1;
            }
            ++pe;
        }
        plen = (size_t)(pe - port_start);
        if (plen == 0 || plen >= port_sz) {
            if (err != NULL && err_sz > 0) {
                snprintf(err, err_sz, "Port is empty or invalid.");
            }
            return -1;
        }
        memcpy(port, port_start, plen);
        port[plen] = '\0';
        port_num = strtol(port, &endptr, 10);
        if (*endptr != '\0' || port_num <= 0 || port_num > 65535) {
            if (err != NULL && err_sz > 0) {
                snprintf(err, err_sz, "Port must be between 1 and 65535.");
            }
            return -1;
        }
        if (*pe == '/') {
            path_start = pe;
        }
    } else {
        snprintf(port, port_sz, "%s", "80");
    }

    if (path_start != NULL) {
        size_t plen = strlen(path_start);
        while (plen > 0 && path_start[plen - 1] == '/') {
            --plen;
        }
        if (plen >= path_sz) {
            if (err != NULL && err_sz > 0) {
                snprintf(err, err_sz, "Base path is too long.");
            }
            return -1;
        }
        memcpy(base_path, path_start, plen);
        base_path[plen] = '\0';
    } else if (path_sz > 0) {
        base_path[0] = '\0';
    }

    return 0;
}

int aetheros_ai_json_escape(const char *src, char *dst, size_t dst_sz)
{
    size_t pos = 0;
    const unsigned char *p;

    if (src == NULL || dst == NULL || dst_sz == 0) {
        return -1;
    }
    dst[0] = '\0';

    for (p = (const unsigned char *)src; *p != '\0'; ++p) {
        unsigned char c = *p;
        switch (c) {
        case '"':
            if (append_str(dst, dst_sz, &pos, "\\\"") != 0) return -1;
            break;
        case '\\':
            if (append_str(dst, dst_sz, &pos, "\\\\") != 0) return -1;
            break;
        case '\b':
            if (append_str(dst, dst_sz, &pos, "\\b") != 0) return -1;
            break;
        case '\f':
            if (append_str(dst, dst_sz, &pos, "\\f") != 0) return -1;
            break;
        case '\n':
            if (append_str(dst, dst_sz, &pos, "\\n") != 0) return -1;
            break;
        case '\r':
            if (append_str(dst, dst_sz, &pos, "\\r") != 0) return -1;
            break;
        case '\t':
            if (append_str(dst, dst_sz, &pos, "\\t") != 0) return -1;
            break;
        default:
            if (c < 0x20) {
                char esc[7];
                snprintf(esc, sizeof(esc), "\\u%04x", (unsigned int)c);
                if (append_str(dst, dst_sz, &pos, esc) != 0) return -1;
            } else {
                if (append_char(dst, dst_sz, &pos, (char)c) != 0) return -1;
            }
            break;
        }
    }
    return 0;
}

int aetheros_ai_build_chat_body(const AetherAiConfig *cfg,
                                const char *system_prompt,
                                const char *user_prompt,
                                char *out, size_t out_sz)
{
    char esc_model[256];
    char esc_sys[4096];
    char esc_user[8192];
    size_t pos = 0;

    if (cfg == NULL || user_prompt == NULL || out == NULL || out_sz == 0) {
        return -1;
    }
    out[0] = '\0';

    if (aetheros_ai_json_escape(cfg->model, esc_model, sizeof(esc_model)) != 0) {
        return -1;
    }
    if (aetheros_ai_json_escape(user_prompt, esc_user, sizeof(esc_user)) != 0) {
        return -1;
    }
    if (system_prompt != NULL && system_prompt[0] != '\0') {
        if (aetheros_ai_json_escape(system_prompt, esc_sys, sizeof(esc_sys)) != 0) {
            return -1;
        }
    } else {
        esc_sys[0] = '\0';
    }

    if (append_str(out, out_sz, &pos, "{\"model\":\"") != 0) return -1;
    if (append_str(out, out_sz, &pos, esc_model) != 0) return -1;
    if (append_str(out, out_sz, &pos, "\",\"messages\":[") != 0) return -1;

    if (esc_sys[0] != '\0') {
        if (append_str(out, out_sz, &pos, "{\"role\":\"system\",\"content\":\"") != 0) return -1;
        if (append_str(out, out_sz, &pos, esc_sys) != 0) return -1;
        if (append_str(out, out_sz, &pos, "\"},") != 0) return -1;
    }

    if (append_str(out, out_sz, &pos, "{\"role\":\"user\",\"content\":\"") != 0) return -1;
    if (append_str(out, out_sz, &pos, esc_user) != 0) return -1;
    if (append_str(out, out_sz, &pos, "\"}]") != 0) return -1;

    if (cfg->provider == AETHEROS_AI_OLLAMA) {
        if (append_str(out, out_sz, &pos, ",\"stream\":false") != 0) return -1;
    }

    if (append_str(out, out_sz, &pos, "}") != 0) return -1;
    return 0;
}

int aetheros_ai_build_http_request(const AetherAiConfig *cfg,
                                   const char *method,
                                   const char *endpoint_path,
                                   const char *body,
                                   char *out, size_t out_sz)
{
    char full_path[256];
    size_t body_len = (body != NULL) ? strlen(body) : 0;
    int written;

    if (cfg == NULL || method == NULL || endpoint_path == NULL || out == NULL || out_sz == 0) {
        return -1;
    }

    if (snprintf(full_path, sizeof(full_path), "%s%s",
                 cfg->base_path, endpoint_path) >= (int)sizeof(full_path)) {
        return -1;
    }

    if (body != NULL && cfg->api_key[0] != '\0') {
        written = snprintf(out, out_sz,
                           "%s %s HTTP/1.1\r\n"
                           "Host: %s:%s\r\n"
                           "User-Agent: AetherOS/0.5.0\r\n"
                           "Accept: application/json\r\n"
                           "Authorization: Bearer %s\r\n"
                           "Content-Type: application/json\r\n"
                           "Content-Length: %lu\r\n"
                           "Connection: close\r\n"
                           "\r\n%s",
                           method, full_path, cfg->host, cfg->port,
                           cfg->api_key, (unsigned long)body_len, body);
    } else if (body != NULL) {
        written = snprintf(out, out_sz,
                           "%s %s HTTP/1.1\r\n"
                           "Host: %s:%s\r\n"
                           "User-Agent: AetherOS/0.5.0\r\n"
                           "Accept: application/json\r\n"
                           "Content-Type: application/json\r\n"
                           "Content-Length: %lu\r\n"
                           "Connection: close\r\n"
                           "\r\n%s",
                           method, full_path, cfg->host, cfg->port,
                           (unsigned long)body_len, body);
    } else if (cfg->api_key[0] != '\0') {
        written = snprintf(out, out_sz,
                           "%s %s HTTP/1.1\r\n"
                           "Host: %s:%s\r\n"
                           "User-Agent: AetherOS/0.5.0\r\n"
                           "Accept: application/json\r\n"
                           "Authorization: Bearer %s\r\n"
                           "Connection: close\r\n"
                           "\r\n",
                           method, full_path, cfg->host, cfg->port, cfg->api_key);
    } else {
        written = snprintf(out, out_sz,
                           "%s %s HTTP/1.1\r\n"
                           "Host: %s:%s\r\n"
                           "User-Agent: AetherOS/0.5.0\r\n"
                           "Accept: application/json\r\n"
                           "Connection: close\r\n"
                           "\r\n",
                           method, full_path, cfg->host, cfg->port);
    }

    if (written < 0 || (size_t)written >= out_sz) {
        return -1;
    }
    return written;
}

static int headers_have_chunked(const char *headers, size_t headers_len)
{
    size_t i = 0;
    while (i < headers_len) {
        const char *line = headers + i;
        size_t line_len = 0;
        while (i + line_len < headers_len && line[line_len] != '\n') {
            ++line_len;
        }
        if (line_len >= 18 && strncasecmp_ascii(line, "Transfer-Encoding:", 18) == 0) {
            size_t j;
            for (j = 18; j + 7 <= line_len; ++j) {
                if (strncasecmp_ascii(line + j, "chunked", 7) == 0) {
                    return 1;
                }
            }
        }
        i += line_len + 1;
    }
    return 0;
}

static int decode_chunked_body(const char *src, size_t src_len,
                               char *dst, size_t dst_sz)
{
    size_t src_pos = 0;
    size_t dst_pos = 0;

    if (dst_sz == 0) {
        return -1;
    }
    dst[0] = '\0';

    while (src_pos < src_len) {
        unsigned long chunk_size = 0;
        int saw_digit = 0;

        while (src_pos < src_len && isxdigit((unsigned char)src[src_pos])) {
            char c = src[src_pos++];
            unsigned long digit;
            saw_digit = 1;
            if (c >= '0' && c <= '9') {
                digit = (unsigned long)(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                digit = (unsigned long)(c - 'a' + 10);
            } else {
                digit = (unsigned long)(c - 'A' + 10);
            }
            if (chunk_size > (0x10000000UL - digit) / 16UL) {
                return -1;
            }
            chunk_size = chunk_size * 16UL + digit;
        }

        if (!saw_digit) {
            return -1;
        }

        while (src_pos < src_len && src[src_pos] != '\n') {
            ++src_pos;
        }
        if (src_pos < src_len && src[src_pos] == '\n') {
            ++src_pos;
        }

        if (chunk_size == 0) {
            return 0;
        }

        if (src_pos + chunk_size > src_len) {
            return -1;
        }

        {
            size_t copy_len = (size_t)chunk_size;
            if (dst_pos + copy_len >= dst_sz) {
                copy_len = dst_sz - 1 - dst_pos;
            }
            if (copy_len > 0) {
                memcpy(dst + dst_pos, src + src_pos, copy_len);
                dst_pos += copy_len;
                dst[dst_pos] = '\0';
            }
        }
        src_pos += (size_t)chunk_size;

        if (src_pos < src_len && src[src_pos] == '\r') {
            ++src_pos;
        }
        if (src_pos < src_len && src[src_pos] == '\n') {
            ++src_pos;
        }
    }

    return 0;
}

int aetheros_ai_parse_http_response(const char *raw, size_t raw_len,
                                    int *status_code,
                                    char *body_out, size_t body_out_sz)
{
    size_t i;
    size_t header_end = 0;
    size_t body_start = 0;
    const char *sp;
    int code = 0;

    if (raw == NULL || body_out == NULL || body_out_sz == 0) {
        return -1;
    }
    body_out[0] = '\0';
    if (status_code != NULL) {
        *status_code = 0;
    }

    for (i = 0; i + 1 < raw_len; ++i) {
        if (i + 3 < raw_len && raw[i] == '\r' && raw[i + 1] == '\n'
            && raw[i + 2] == '\r' && raw[i + 3] == '\n') {
            header_end = i;
            body_start = i + 4;
            break;
        }
        if (raw[i] == '\n' && raw[i + 1] == '\n') {
            header_end = i;
            body_start = i + 2;
            break;
        }
    }

    if (body_start == 0 || strncmp(raw, "HTTP/", 5) != 0) {
        return -1;
    }

    sp = strchr(raw, ' ');
    if (sp == NULL || (size_t)(sp - raw) >= header_end) {
        return -1;
    }
    while (*sp == ' ') {
        ++sp;
    }
    if (!isdigit((unsigned char)sp[0]) || !isdigit((unsigned char)sp[1])
        || !isdigit((unsigned char)sp[2])) {
        return -1;
    }
    code = (sp[0] - '0') * 100 + (sp[1] - '0') * 10 + (sp[2] - '0');
    if (status_code != NULL) {
        *status_code = code;
    }

    if (headers_have_chunked(raw, header_end)) {
        return decode_chunked_body(raw + body_start, raw_len - body_start,
                                   body_out, body_out_sz);
    }

    {
        size_t copy_len = raw_len - body_start;
        if (copy_len >= body_out_sz) {
            copy_len = body_out_sz - 1;
        }
        memcpy(body_out, raw + body_start, copy_len);
        body_out[copy_len] = '\0';
    }
    return 0;
}

static int hex_val(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int append_utf8(char *dst, size_t dst_sz, size_t *pos, unsigned int cp)
{
    if (cp <= 0x7FU) {
        return append_char(dst, dst_sz, pos, (char)cp);
    }
    if (cp <= 0x7FFU) {
        if (append_char(dst, dst_sz, pos, (char)(0xC0U | (cp >> 6))) != 0) return -1;
        return append_char(dst, dst_sz, pos, (char)(0x80U | (cp & 0x3FU)));
    }
    if (append_char(dst, dst_sz, pos, (char)(0xE0U | (cp >> 12))) != 0) return -1;
    if (append_char(dst, dst_sz, pos, (char)(0x80U | ((cp >> 6) & 0x3FU))) != 0) return -1;
    return append_char(dst, dst_sz, pos, (char)(0x80U | (cp & 0x3FU)));
}

/*
 * Parses a JSON string token starting at quote_pos (pointing to '"').
 * Advances *next_pos past the closing '"'. Returns 0 on success.
 */
static int parse_json_string_token(const char *quote_pos,
                                   char *out, size_t out_sz,
                                   const char **next_pos)
{
    const char *p = quote_pos;
    size_t pos = 0;

    if (*p != '"') {
        return -1;
    }
    ++p;
    if (out != NULL && out_sz > 0) {
        out[0] = '\0';
    }

    while (*p != '\0' && *p != '"') {
        if (*p == '\\') {
            ++p;
            if (*p == '\0') {
                return -1;
            }
            switch (*p) {
            case '"':
            case '\\':
            case '/':
                if (out != NULL && append_char(out, out_sz, &pos, *p) != 0) return -1;
                ++p;
                break;
            case 'b':
                if (out != NULL && append_char(out, out_sz, &pos, '\b') != 0) return -1;
                ++p;
                break;
            case 'f':
                if (out != NULL && append_char(out, out_sz, &pos, '\f') != 0) return -1;
                ++p;
                break;
            case 'n':
                if (out != NULL && append_char(out, out_sz, &pos, '\n') != 0) return -1;
                ++p;
                break;
            case 'r':
                if (out != NULL && append_char(out, out_sz, &pos, '\r') != 0) return -1;
                ++p;
                break;
            case 't':
                if (out != NULL && append_char(out, out_sz, &pos, '\t') != 0) return -1;
                ++p;
                break;
            case 'u': {
                int h0, h1, h2, h3;
                unsigned int cp;
                if (!p[1] || !p[2] || !p[3] || !p[4]) return -1;
                h0 = hex_val(p[1]);
                h1 = hex_val(p[2]);
                h2 = hex_val(p[3]);
                h3 = hex_val(p[4]);
                if (h0 < 0 || h1 < 0 || h2 < 0 || h3 < 0) return -1;
                cp = (unsigned int)((h0 << 12) | (h1 << 8) | (h2 << 4) | h3);
                if (out != NULL && append_utf8(out, out_sz, &pos, cp) != 0) return -1;
                p += 5;
                break;
            }
            default:
                if (out != NULL && append_char(out, out_sz, &pos, *p) != 0) return -1;
                ++p;
                break;
            }
        } else {
            if (out != NULL && append_char(out, out_sz, &pos, *p) != 0) return -1;
            ++p;
        }
    }

    if (*p != '"') {
        return -1;
    }
    if (next_pos != NULL) {
        *next_pos = p + 1;
    }
    return 0;
}

static const char *find_key_value_in_range(const char *start, const char *end,
                                           const char *target_key, int target_depth)
{
    const char *p = start;
    int depth = 0;
    int entered = 0;

    while (p < end && *p != '\0') {
        if (*p == '{' || *p == '[') {
            ++depth;
            entered = 1;
            ++p;
        } else if (*p == '}' || *p == ']') {
            --depth;
            ++p;
            if (entered && depth <= 0) {
                break;
            }
        } else if (*p == '"') {
            char key_buf[128];
            const char *after_str = NULL;
            if (parse_json_string_token(p, key_buf, sizeof(key_buf), &after_str) != 0) {
                if (parse_json_string_token(p, NULL, 0, &after_str) != 0) {
                    return NULL;
                }
                p = after_str;
                continue;
            }
            p = skip_ws(after_str);
            if (*p == ':') {
                const char *val = skip_ws(p + 1);
                if ((target_depth < 0 || depth == target_depth)
                    && strcmp(key_buf, target_key) == 0) {
                    return val;
                }
            }
        } else {
            ++p;
        }
    }
    return NULL;
}

int aetheros_ai_extract_json_string(const char *json, const char *key,
                                    char *out, size_t out_sz)
{
    const char *val;

    if (json == NULL || key == NULL || out == NULL || out_sz == 0) {
        return -1;
    }
    out[0] = '\0';

    val = find_key_value_in_range(json, json + strlen(json), key, -1);
    if (val == NULL || *val != '"') {
        return -1;
    }
    return parse_json_string_token(val, out, out_sz, NULL);
}

int aetheros_ai_extract_reply(AetherAiProvider provider,
                              const char *json,
                              char *out, size_t out_sz)
{
    const char *end;
    const char *err_val;

    if (json == NULL || out == NULL || out_sz == 0) {
        return -1;
    }
    out[0] = '\0';
    end = json + strlen(json);

    err_val = find_key_value_in_range(json, end, "error", 1);
    if (err_val != NULL) {
        if (*err_val == '"') {
            if (parse_json_string_token(err_val, out, out_sz, NULL) == 0) {
                return -2;
            }
        } else if (*err_val == '{') {
            const char *msg_val = find_key_value_in_range(err_val, end, "message", 1);
            if (msg_val != NULL && *msg_val == '"'
                && parse_json_string_token(msg_val, out, out_sz, NULL) == 0) {
                return -2;
            }
        }
    }

    if (provider == AETHEROS_AI_OLLAMA) {
        const char *msg_val = find_key_value_in_range(json, end, "message", 1);
        if (msg_val != NULL && *msg_val == '{') {
            const char *content_val = find_key_value_in_range(msg_val, end, "content", 1);
            if (content_val != NULL && *content_val == '"'
                && parse_json_string_token(content_val, out, out_sz, NULL) == 0) {
                return 0;
            }
        }
        if (aetheros_ai_extract_json_string(json, "response", out, out_sz) == 0) {
            return 0;
        }
    } else {
        const char *choices_val = find_key_value_in_range(json, end, "choices", 1);
        const char *search_start = (choices_val != NULL) ? choices_val : json;
        const char *msg_val = find_key_value_in_range(search_start, end, "message", -1);
        if (msg_val != NULL && *msg_val == '{') {
            const char *content_val = find_key_value_in_range(msg_val, end, "content", 1);
            if (content_val != NULL && *content_val == '"'
                && parse_json_string_token(content_val, out, out_sz, NULL) == 0) {
                return 0;
            }
        }
        if (aetheros_ai_extract_json_string(search_start, "content", out, out_sz) == 0) {
            return 0;
        }
    }

    return -1;
}

int aetheros_ai_extract_models(AetherAiProvider provider,
                               const char *json,
                               char (*models)[128],
                               int max_models)
{
    const char *end;
    const char *arr;
    const char *p;
    const char *target_key = (provider == AETHEROS_AI_OLLAMA) ? "name" : "id";
    const char *array_key = (provider == AETHEROS_AI_OLLAMA) ? "models" : "data";
    int depth = 0;
    int count = 0;

    if (json == NULL || models == NULL || max_models <= 0) {
        return 0;
    }
    end = json + strlen(json);
    arr = find_key_value_in_range(json, end, array_key, 1);
    if (arr == NULL || *arr != '[') {
        return 0;
    }

    p = arr;
    while (p < end && *p != '\0' && count < max_models) {
        if (*p == '[' || *p == '{') {
            ++depth;
            ++p;
        } else if (*p == ']' || *p == '}') {
            --depth;
            ++p;
            if (depth <= 0) {
                break;
            }
        } else if (*p == '"') {
            char key_buf[128];
            const char *after_str = NULL;
            if (parse_json_string_token(p, key_buf, sizeof(key_buf), &after_str) != 0) {
                if (parse_json_string_token(p, NULL, 0, &after_str) != 0) {
                    break;
                }
                p = after_str;
                continue;
            }
            p = skip_ws(after_str);
            if (*p == ':') {
                const char *val = skip_ws(p + 1);
                if (depth == 2 && strcmp(key_buf, target_key) == 0 && *val == '"') {
                    if (parse_json_string_token(val, models[count], 128, &after_str) == 0) {
                        ++count;
                        p = after_str;
                        continue;
                    }
                }
            }
        } else {
            ++p;
        }
    }
    return count;
}
