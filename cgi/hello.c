#include <stdio.h>
#include <stdlib.h>

int main(void) {
    const char *qs = getenv("QUERY_STRING");
    const char *method = getenv("REQUEST_METHOD");
    printf("Content-Type: text/html\r\n\r\n");
    printf("<h1>Hello from C CGI</h1>");
    printf("<p>Method: %s</p>", method ? method : "(none)");
    printf("<p>Query: %s</p>", qs ? qs : "(none)");
    return 0;
}
