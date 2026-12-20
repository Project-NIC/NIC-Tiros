/* NIC-Tiros — Ham's web server (http.h): a thread on port 80 over Zephyr's sockets, one request at
 * a time; a client silent for 5 s is let go, so a stalled one never holds the page up for long. */
#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/socket.h>
#include "http.h"

LOG_MODULE_REGISTER(http, LOG_LEVEL_INF);

#define HEAD_MAX 1024
#define BODY_MAX 12288          /* a table of 3200 characters, each sent as up to three */

struct http_conn {
	int fd;
};

static http_handler handler;
static char rx[HEAD_MAX + BODY_MAX + 1];

static const char *reason(int status)
{
	switch (status) {
	case 200: return "OK";
	case 400: return "Bad Request";
	case 401: return "Unauthorized";
	case 403: return "Forbidden";
	case 404: return "Not Found";
	case 409: return "Conflict";
	case 413: return "Content Too Large";
	case 422: return "Unprocessable Content";
	default: return "Error";
	}
}

int http_write(struct http_conn *c, const void *p, size_t n)
{
	const char *b = p;
	while (n) {
		ssize_t k = zsock_send(c->fd, b, n, 0);
		if (k <= 0) {
			return -1;
		}
		b += k;
		n -= k;
	}
	return 0;
}

static void head(struct http_conn *c, int status, const char *type, const char *extra, long len)
{
	char h[256];
	int n = snprintf(h, sizeof(h), "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nConnection: close\r\n",
			 status, reason(status), type);
	if (len >= 0) {
		n += snprintf(h + n, sizeof(h) - n, "Content-Length: %ld\r\n", len);
	}
	http_write(c, h, n);
	if (extra) {
		http_write(c, extra, strlen(extra));
	}
	http_write(c, "\r\n", 2);
}

void http_reply(struct http_conn *c, int status, const char *type, const char *extra,
		const void *body, size_t len)
{
	head(c, status, type, extra, (long)len);
	http_write(c, body, len);
}

void http_open(struct http_conn *c, int status, const char *type, const char *extra)
{
	head(c, status, type, extra, -1);
}

static void serve(int fd)
{
	struct http_conn c = { fd };
	struct http_req r;
	size_t n = 0;
	int h = 0;
	/* the head, then the body its length names */
	while (n < sizeof(rx) - 1) {
		ssize_t k = zsock_recv(fd, rx + n, sizeof(rx) - 1 - n, 0);
		if (k <= 0) {
			return;
		}
		n += k;
		if (!h) {
			h = http_head(rx, n, &r);
			if (h < 0 || (!h && n >= HEAD_MAX)) {
				http_reply(&c, 400, "text/plain", NULL, "", 0);
				return;
			}
			if (h && r.content_len > BODY_MAX) {
				http_reply(&c, 413, "text/plain", NULL, "", 0);
				return;
			}
		}
		if (h && n >= h + r.content_len) {
			break;
		}
	}
	if (!h || n < h + r.content_len) {
		return;
	}
	rx[h + r.content_len] = 0;
	handler(&c, &r, rx + h, r.content_len);
}

static void server(void *a, void *b, void *d)
{
	struct net_sockaddr_in at = { .sin_family = NET_AF_INET, .sin_port = net_htons(80) };
	struct zsock_timeval tv = { .tv_sec = 5 };
	int one = 1, s;
	ARG_UNUSED(a); ARG_UNUSED(b); ARG_UNUSED(d);

	for (;;) {
		s = zsock_socket(NET_AF_INET, NET_SOCK_STREAM, NET_IPPROTO_TCP);
		if (s >= 0) {
			zsock_setsockopt(s, ZSOCK_SOL_SOCKET, ZSOCK_SO_REUSEADDR, &one, sizeof(one));
			if (!zsock_bind(s, (struct net_sockaddr *)&at, sizeof(at)) && !zsock_listen(s, 4)) {
				break;
			}
			zsock_close(s);
		}
		LOG_ERR("port 80 not open; again in 1 s");
		k_sleep(K_SECONDS(1));
	}
	for (;;) {
		int fd = zsock_accept(s, NULL, NULL);
		if (fd < 0) {
			k_sleep(K_MSEC(100));
			continue;
		}
		zsock_setsockopt(fd, ZSOCK_SOL_SOCKET, ZSOCK_SO_RCVTIMEO, &tv, sizeof(tv));
		zsock_setsockopt(fd, ZSOCK_SOL_SOCKET, ZSOCK_SO_SNDTIMEO, &tv, sizeof(tv));
		serve(fd);
		zsock_close(fd);
	}
}

K_THREAD_STACK_DEFINE(http_stack, 6144);
static struct k_thread http_thread;

int http_start(http_handler h)
{
	handler = h;
	k_thread_create(&http_thread, http_stack, K_THREAD_STACK_SIZEOF(http_stack), server, NULL,
			NULL, NULL, K_PRIO_PREEMPT(8), 0, K_NO_WAIT);
	k_thread_name_set(&http_thread, "http");
	return 0;
}
