/* NIC-Tiros — Ham's web server's parse (http.h): plain C, no system's calls. */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "http.h"

static void copy(char *out, size_t cap, const char *p, size_t n)
{
	n = n < cap - 1 ? n : cap - 1;
	memcpy(out, p, n);
	out[n] = 0;
}

static int same(const char *a, const char *b, size_t n)
{
	for (size_t i = 0; i < n; i++) {
		if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) {
			return 0;
		}
	}
	return 1;
}

int http_head(const char *buf, size_t n, struct http_req *r)
{
	const char *end = 0, *p, *e, *line;
	for (size_t i = 0; i + 3 < n; i++) {
		if (!memcmp(buf + i, "\r\n\r\n", 4)) {
			end = buf + i + 2;           /* the last header line's end */
			break;
		}
	}
	if (!end) {
		return 0;
	}
	memset(r, 0, sizeof(*r));
	/* the request line: METHOD SP target SP version */
	e = memchr(buf, ' ', end - buf);
	if (!e || e == buf || e - buf >= (long)sizeof(r->method)) {
		return -1;
	}
	copy(r->method, sizeof(r->method), buf, e - buf);
	p = e + 1;
	e = memchr(p, ' ', end - p);
	if (!e || *p != '/') {
		return -1;
	}
	const char *q = memchr(p, '?', e - p);
	if ((q ? q : e) - p >= (long)sizeof(r->path) || (q && e - q - 1 >= (long)sizeof(r->query))) {
		return -1;
	}
	copy(r->path, sizeof(r->path), p, (q ? q : e) - p);
	if (q) {
		copy(r->query, sizeof(r->query), q + 1, e - q - 1);
	}
	line = memchr(e, '\n', end - e);
	/* the header lines Ham reads: Content-Length and X-Ham-Token */
	while (line && line + 1 < end) {
		const char *s = line + 1, *le = memchr(s, '\r', end - s), *v;
		if (!le) {
			break;
		}
		v = memchr(s, ':', le - s);
		if (v) {
			size_t kl = v - s;
			for (v++; v < le && (*v == ' ' || *v == '\t'); v++) {
			}
			if (kl == 14 && same(s, "Content-Length", 14)) {
				char num[12];
				if (le - v < 1 || le - v > 10) {
					return -1;
				}
				copy(num, sizeof(num), v, le - v);
				for (char *d = num; *d; d++) {
					if (!isdigit((unsigned char)*d)) {
						return -1;
					}
				}
				r->content_len = strtoul(num, 0, 10);
			} else if (kl == 11 && same(s, "X-Ham-Token", 11)) {
				copy(r->token, sizeof(r->token), v, le - v);
			}
		}
		line = le + 1;
	}
	return (int)(end - buf) + 2;
}

static int hex(int c)
{
	return isdigit(c) ? c - '0' : tolower(c) - 'a' + 10;
}

int http_form(const char *s, const char *key, char *out, size_t cap)
{
	size_t kl = strlen(key);
	if (!s || !cap) {
		return -1;
	}
	for (const char *p = s; *p; ) {
		const char *amp = strchr(p, '&');
		const char *end = amp ? amp : p + strlen(p);
		if ((size_t)(end - p) > kl && !strncmp(p, key, kl) && p[kl] == '=') {
			size_t n = 0;
			for (const char *v = p + kl + 1; v < end && n + 1 < cap; v++) {
				if (*v == '+') {
					out[n++] = ' ';
				} else if (*v == '%' && v + 2 < end && isxdigit((unsigned char)v[1]) &&
					   isxdigit((unsigned char)v[2])) {
					out[n++] = (char)(hex((unsigned char)v[1]) * 16 + hex((unsigned char)v[2]));
					v += 2;
				} else {
					out[n++] = *v;
				}
			}
			out[n] = 0;
			return 0;
		}
		if ((size_t)(end - p) == kl && !strncmp(p, key, kl)) {
			out[0] = 0;                  /* "key" alone: an empty value */
			return 0;
		}
		p = amp ? amp + 1 : end;
	}
	return -1;
}
