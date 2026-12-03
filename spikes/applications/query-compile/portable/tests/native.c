#include "app.h"
#include <stdio.h>
#include <stdlib.h>
/* Test transport only: a word-framed caller-owned arena over stdin/stdout. */
int main(void) {
    uint32_t header[3];
    if(fread(header,sizeof(uint32_t),3,stdin)!=3) return 1;
    uint32_t cap=header[0], in=header[1], used=header[2];
    if(cap<2 || cap>16777216 || used>cap) return 2;
    uint32_t *p=calloc(cap,sizeof(*p));
    if(!p) return 3;
    uint32_t base=app_init(p,cap);
    if(!base || used<base || fread(p+base,4,used-base,stdin)!=used-base) return 4;
    p[0]=used;
#ifdef APP_HAS_EVALUATION_CLOCK
    const char *clock=getenv("PARITY_TEST_UNIX_MS");
    uint32_t result;
    if(clock) {
        uint64_t ms=(uint64_t)strtoll(clock,NULL,10);
        result=app_run_at(p,cap,in,(uint32_t)ms,(uint32_t)(ms>>32));
    } else result=app_run_now(p,cap,in);
#else
    uint32_t result=app_run(p,cap,in);
#endif
    if(fwrite(&result,4,1,stdout)!=1 || fwrite(p,4,p[0],stdout)!=p[0]) return 5;
    free(p); return 0;
}
