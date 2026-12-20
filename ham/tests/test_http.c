/* NIC-Tiros — Ham's web server's parse (zephyr/src/httpmsg.c) on the host: the head, its length
 * and token, a form's values URL-decoded, what is refused. */
#include <stdio.h>
#include <string.h>
#include "http.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(void)
{
	struct http_req r;
	char v[64];
	const char *get = "GET /api/set?number=7 HTTP/1.1\r\nHost: ham.local\r\nx-ham-token: abc123\r\n\r\n";
	const char *post = "POST /api/wifi HTTP/1.1\r\nContent-Length: 26\r\n\r\nssid=My+Net&pass=a%26b%3Dc";

	CHECK(http_head(get, strlen(get), &r) == (int)strlen(get));
	CHECK(!strcmp(r.method, "GET") && !strcmp(r.path, "/api/set") && !strcmp(r.query, "number=7"));
	CHECK(!strcmp(r.token, "abc123") && r.content_len == 0);
	CHECK(!http_form(r.query, "number", v, sizeof(v)) && !strcmp(v, "7"));

	int h = http_head(post, strlen(post), &r);
	CHECK(h > 0 && r.content_len == 26 && !strcmp(r.path, "/api/wifi") && !r.query[0]);
	CHECK(strlen(post + h) == 26);
	CHECK(!http_form(post + h, "ssid", v, sizeof(v)) && !strcmp(v, "My Net"));
	CHECK(!http_form(post + h, "pass", v, sizeof(v)) && !strcmp(v, "a&b=c"));
	CHECK(http_form(post + h, "pas", v, sizeof(v)) == -1);
	CHECK(!http_form("on=1&x", "x", v, sizeof(v)) && !v[0]);
	CHECK(!http_form("text=abcdef", "text", v, 4) && !strcmp(v, "abc"));   /* cut to its room */
	CHECK(!http_form("a=%4", "a", v, sizeof(v)) && !strcmp(v, "%4"));       /* a broken escape kept */

	CHECK(http_head("GET / HTTP/1.1\r\nHost: x\r\n", 25, &r) == 0);         /* not all there yet */
	CHECK(http_head("GET\r\n\r\n", 7, &r) == -1);
	CHECK(http_head("GET nothing HTTP/1.1\r\n\r\n", 24, &r) == -1);
	CHECK(http_head("POST / HTTP/1.1\r\nContent-Length: 12a\r\n\r\n", 40, &r) == -1);
	char longpath[200] = "GET /";
	memset(longpath + 5, 'a', 100);
	strcpy(longpath + 105, " HTTP/1.1\r\n\r\n");
	CHECK(http_head(longpath, strlen(longpath), &r) == -1);

	printf(fails ? "test_http: %d failed\n" : "test_http: all passed\n", fails);
	return fails != 0;
}
