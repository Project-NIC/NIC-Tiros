/* NIC-Tiros — Ham's web server: one request at a time on port 80, each connection closed after its
 * answer. The head's parse and a form's values (httpmsg.c) are plain C, tested on the host. */
#pragma once
#include <stddef.h>

struct http_req {
	char method[8];
	char path[64];
	char query[64];
	char token[40];          /* X-Ham-Token */
	size_t content_len;
};

/* The head parsed from buf[0..n): its length with the blank line, 0 not all there yet, −1 bad. */
int http_head(const char *buf, size_t n, struct http_req *r);
/* A key's value in a form or a query ("a=1&b=x%20y"), URL-decoded; 0 found, −1 not. */
int http_form(const char *s, const char *key, char *out, size_t cap);

struct http_conn;
/* The body ends with a 0 after its length. */
typedef void (*http_handler)(struct http_conn *c, const struct http_req *r, char *body, size_t len);
int http_start(http_handler h);
/* A whole answer, its length given; extra: more header lines, each ending in "\r\n", or NULL. */
void http_reply(struct http_conn *c, int status, const char *type, const char *extra,
		const void *body, size_t len);
/* An answer whose body runs to the connection's close, written in parts. */
void http_open(struct http_conn *c, int status, const char *type, const char *extra);
int http_write(struct http_conn *c, const void *p, size_t n);   /* 0 sent */
