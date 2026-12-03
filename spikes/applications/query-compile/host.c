/* Example native embedder. Expat supplies generic expanded-name events.
   No selected paths, query constants or membership logic live here. */
#include "query.h"
#include <expat.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t live;
void *boundary_alloc(size_t n) {
    void *p=malloc(n);
    if (!p) abort();
    ++live;
    return p;
}
void boundary_free(void *p) {
    if (p) { --live; free(p); }
}

typedef struct {
    XML_Parser parser;
    query_state *state;
    query_field *fields;
    size_t depth,capacity;
} input;
static query_text text(const char *s) {
    return (query_text){(const uint8_t*)s,strlen(s)};
}
static query_name name(const char *s) {
    const char *separator=strchr(s,31);
    if (!separator) return (query_name){{0},text(s)};
    return (query_name){{(const uint8_t*)s,(size_t)(separator-s)},text(separator+1)};
}
static void XMLCALL start(void *user,const char *element,const char **attrs) {
    input *in=user;
    size_t n=0;
    while (attrs[2*n]) ++n;
    if (n>in->capacity) {
        if (n>SIZE_MAX/sizeof(*in->fields)) abort();
        query_field *p=realloc(in->fields,n*sizeof(*p));
        if (!p) abort();
        in->fields=p;
        in->capacity=n;
    }
    for (size_t i=0;i<n;++i) in->fields[i]=(query_field){name(attrs[2*i]),text(attrs[2*i+1])};
    query_visit(in->state,++in->depth,name(element),in->fields,n);
}
static void XMLCALL end(void *user,const char *unused) {
    (void)unused;
    --((input*)user)->depth;
}
/* This sample host has no external entity resolver. */
static int XMLCALL external(XML_Parser p,const char *context,const char *base,const char *system,const char *public_id) {
    (void)p; (void)context; (void)base; (void)system; (void)public_id;
    return XML_STATUS_ERROR;
}
static void emit(void *ctx,query_text s) {
    bool *first=ctx;
    if (!*first) putchar(',');
    *first=false;
    putchar('"');
    for (size_t i=0;i<s.len;++i) {
        unsigned b=s.ptr[i];
        if (b=='"' || b=='\\') { putchar('\\'); putchar((int)b); }
        else if (b<32) printf("\\u%04x",b);
        else putchar((int)b);
    }
    putchar('"');
}
int main(int argc,char **argv) {
    query_binding binding=QUERY_DOCUMENT;
    if (argc==2 && !strcmp(argv[1],"--unbound")) binding=QUERY_UNBOUND;
    else if (argc==2 && !strcmp(argv[1],"--wrong-type")) binding=QUERY_WRONG_TYPE;
    else if (argc!=1) return 2;
    input in={0};
    query_status status=query_begin(binding,&in.state);
    if (status!=QUERY_OK) {
        fprintf(stderr,"%s\n",status==QUERY_XPDY0002?"XPDY0002":"XPTY0004");
        return 1;
    }
    in.parser=XML_ParserCreateNS(NULL,31);
    if (!in.parser) abort();
    XML_SetUserData(in.parser,&in);
    XML_SetElementHandler(in.parser,start,end);
    XML_SetExternalEntityRefHandler(in.parser,external);
    XML_SetParamEntityParsing(in.parser,XML_PARAM_ENTITY_PARSING_ALWAYS);
    bool ok=true;
    char buffer[8192];
    for (;;) {
        size_t count=fread(buffer,1,sizeof(buffer),stdin);
        if (ferror(stdin)) { perror("input"); ok=false; break; }
        if (XML_Parse(in.parser,buffer,(int)count,count==0)==XML_STATUS_ERROR) {
            fprintf(stderr,"invalid XML input: %s\n",
                    XML_ErrorString(XML_GetErrorCode(in.parser)));
            ok=false;
            break;
        }
        if (!count) break;
    }
    if (ok) {
        bool first=true;
        putchar('[');
        query_result(in.state,emit,&first);
        puts("]");
    }
    XML_ParserFree(in.parser);
    free(in.fields);
    query_drop(in.state);
    if (live) abort();
    return ok ? 0 : 1;
}
