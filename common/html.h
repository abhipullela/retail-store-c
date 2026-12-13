#ifndef HTML_H
#define HTML_H
void html_escape(const char *s);                          /* prints escaped text */
void html_set_user(const char *name, const char *role);
void html_begin(const char *title, const char *extra_headers);
void html_end(void);
void html_fatal(const char *msg);                         /* 500 page, exits */
#endif
