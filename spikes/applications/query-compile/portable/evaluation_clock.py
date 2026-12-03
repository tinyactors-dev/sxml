"""An evaluation instant is explicit data at the freestanding ABI."""
from .ir import call, lit, node, op
from .semantic import INT, box, data, field

CURRENT = {'current-dateTime':'dateTimeStamp','current-date':'date','current-time':'time'}

HEADER = """
#define APP_HAS_EVALUATION_CLOCK 1
uint32_t app_run_at(uint32_t *words,uint32_t capacity,uint32_t input,uint32_t unix_ms_low,uint32_t unix_ms_high);
#if defined(__STDC_HOSTED__) && __STDC_HOSTED__ && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#include <time.h>
static inline uint32_t app_run_now(uint32_t *words,uint32_t capacity,uint32_t input) {
    struct timespec now;
    if (timespec_get(&now,TIME_UTC)!=TIME_UTC) return app_run(words,capacity,input);
    uint64_t ms=(uint64_t)now.tv_sec*UINT64_C(1000)+(uint64_t)(now.tv_nsec/1000000);
    return app_run_at(words,capacity,input,(uint32_t)ms,(uint32_t)(ms>>32));
}
#endif
"""

JS = """
function sampleClock(value) {
    if (typeof value==="function") value=value();
    if (value===undefined) value=Date.now();
    if (value===null) return null;
    if (typeof value!=="bigint" && !Number.isSafeInteger(value))
        throw TypeError("expected integer Unix milliseconds");
    const millis=BigInt(value);
    if (BigInt.asIntN(64,millis)!==millis) throw RangeError("Unix milliseconds outside signed 64-bit range");
    return [Number(BigInt.asUintN(32,millis)),Number(BigInt.asUintN(32,millis>>32n))];
}
"""


def current(c,b,kind):
    from .calendar_values import library, pack, project
    absent=b.branch(op('not',node('evaluation-clock',word='present')))
    absent.bind(op('fail',c.error_number('XPDY0002')))
    low=b.bind(box(b,INT,node('evaluation-clock',word='low')))
    high=b.bind(box(b,INT,node('evaluation-clock',word='high')))
    radix=c.integer_literal(1<<32)
    signed=b.branch(op('ge',data(high),lit(1<<31)))
    signed.set(high,call('integerOp',lit(1),high,radix))
    upper=b.bind(call('integerOp',lit(2),high,radix))
    millis=b.bind(call('integerOp',lit(0),upper,low))
    parts=library(c,b,'unix-time',[b.vector([millis])])
    instant=pack(c,b,'dateTimeStamp',parts)
    if kind=='dateTimeStamp':return b.vector([instant])
    return b.vector([project(c,b,kind,[field(data(instant),i) for i in range(5)])])
