"""A held-out package with WIT, XML and one query. No app-specific C or JS sources."""
from pathlib import Path
import subprocess as sp
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as work:
    d = Path(work)
    (d/"interface.wit").write_text("""package examples:meter;
interface api {
  record reading { channel: u8, value: u8 }
  variant outcome { more(u32), sample(reading) }
  decode: func(input: list<u8>) -> outcome;
}
world meter { export api; }
""")
    (d/"package.xml").write_text('''<package world="meter" interface="interface.wit">
<query source="meter.xq" context="meter.xml" output="plan.xml"/>
<xpath source="$build/plan.xml" output="reads.h"/>
</package>''')
    (d/"meter.xq").write_text('''<kernels>{
      for $f in /meter/sample
      return <function name="read_{$f/@name}" returns="u32"><param name="b" type="octets" min-count="2"/>
        <xpath>{concat("$b[",xs:integer($f/@octet),"]")}</xpath></function>,
      <bind-record export="decode" width="2" short="more" ready="sample">{
        for $f in /meter/sample return <field name="{$f/@name}" kernel="read_{$f/@name}"/>
      }</bind-record>
    }</kernels>''')
    (d/"main.c").write_text('''#include "meter.h"
#include <assert.h>
#include <stdlib.h>
void *boundary_alloc(size_t n) {return malloc(n);}
void boundary_free(void *p) {free(p);}
int main(int argc, char **argv) {
  unsigned char data[] = {7,43};
  meter_list_u8_t input={data,1};
  exports_examples_meter_api_outcome_t r;
  exports_examples_meter_api_decode(&input,&r);
  assert(r.tag==EXPORTS_EXAMPLES_METER_API_OUTCOME_MORE && r.val.more==1);
  input.len=2; exports_examples_meter_api_decode(&input,&r);
  assert(r.tag==EXPORTS_EXAMPLES_METER_API_OUTCOME_SAMPLE && r.val.sample.value==atoi(argv[1]));
  return argc!=2;
}''')
    for first,expected in [(1,43),(2,7)]:
        (d/"meter.xml").write_text(f'<meter><sample name="channel" octet="{first}"/><sample name="value" octet="{3-first}"/></meter>')
        sp.run([root/"compile",d,"--out",d/"out"],check=True)
        sp.run(["cc","-Iout","main.c","out/libmeter.a","-o","run"],cwd=d,check=True)
        sp.run([d/"run",str(expected)],check=True)
        sp.run(["node","--input-type=module","-e","""globalThis.WebAssembly=undefined;
          const {api}=await (await import('./out/js/meter.js')).instantiate({});
          if(api.decode(Uint8Array.of(7)).val!==1 ||
             api.decode(Uint8Array.of(7,43)).val.value!==+process.argv[1]) process.exit(1);""",str(expected)],cwd=d,check=True)
    (d/"meter.xml").write_text('<meter><sample name="channel" octet="3"/><sample name="value" octet="2"/></meter>')
    rejected=sp.run([root/"compile",d,"--target","native","--out",d/"out"],capture_output=True,text=True)
    assert rejected.returncode and "cannot prove $b[3] exists" in rejected.stderr, rejected.stderr
    print("New vocabulary passed for two layouts in native C and JS; unproven third octet rejected.")
