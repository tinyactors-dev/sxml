#ifndef SPECIALIZED_QUERY_H
#define SPECIALIZED_QUERY_H
#include <stddef.h>
#include <stdint.h>
typedef struct { const uint8_t *ptr; size_t len; } query_text;
typedef struct { query_text uri, local; } query_name;
typedef struct { query_name name; query_text value; } query_field;
typedef struct query_state query_state;
/* One external binding, with its source name recorded in plan.xml. */
typedef enum { QUERY_DOCUMENT, QUERY_UNBOUND, QUERY_WRONG_TYPE } query_binding;
typedef enum { QUERY_OK, QUERY_XPDY0002, QUERY_XPTY0004 } query_status;
query_status query_begin(query_binding binding, query_state **out);
/* Deliver element starts of a valid document in order. Depth 1 means a child
   of the document. Names are expanded, values are UTF-8 XDM string values.
   Input spans are borrowed only during this call. */
void query_visit(query_state *s, size_t depth, query_name name,
                 const query_field *fields, size_t count);
/* Deliver each xs:string in order. The callback borrows it for the call. */
void query_result(const query_state *s, void (*emit)(void *,query_text), void *context);
void query_drop(query_state *s);
#endif
