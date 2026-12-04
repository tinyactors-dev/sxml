// The application contract transports JSON values as tagged records. Aggregate
// identity is local to an incoming message and survives a guest continuation.
export function encode(value, epoch) {
  let next = 0;
  function item(value, depth) {
    if (depth > 48) throw RangeError("message depth limit");
    const record = value !== null && typeof value === "object" &&
      [null, Object.prototype].includes(Object.getPrototypeOf(value));
    const kind = value === null ? "null" : Array.isArray(value) ? "array" : record ? "record" :
      ({boolean:"bool", number:"int", string:"str"})[typeof value];
    if (!kind || (kind === "int" && (!Number.isInteger(value) || value < 0 || value > 0xffffffff)))
      throw TypeError("expected a guest JSON value");
    const aggregate = kind === "array" || kind === "record";
    return {
      kind, keys:kind === "record" ? Object.keys(value) : [],
      text:aggregate ? epoch : kind === "str" ? value : "",
      num:aggregate ? ++next : kind === "int" || kind === "bool" ? Number(value) : 0,
      items:aggregate ? Object.values(value).map(v => item(v, depth + 1)) : []
    };
  }
  return item(value, 0);
}

export function decode(value) {
  switch (value.kind) {
    case "record": return Object.fromEntries(value.keys.map((k,i) => [k,decode(value.items[i])]));
    case "array": return value.items.map(decode);
    case "bool": return !!value.num;
    case "int": return value.num;
    case "str": return value.text;
    case "null": return null;
    default: throw TypeError("unexpected guest value " + value.kind);
  }
}

export function fresh(fuel, quota) {
  return {pc:1,fuel,quota,ticket:0,phase:"new",reason:"",name:"",value:encode(null,""),
    stack:[],locals:[],scopes:[],loops:[]};
}

export async function execute(runner, source, input, {tools = new Map(), authorize = () => false} = {}) {
  let session = {program:[], state:fresh(250000,8)};
  let signal = "start", value = encode(input,"input");
  for (;;) {
    session = runner.run({source, session, signal, ticket:session.state.ticket, value});
    const state = session.state;
    if (state.phase === "done") return {tag:"done",value:decode(state.value),remaining:state.fuel};
    if (state.phase === "failed") return {tag:"failed",code:state.reason,offset:null,remaining:state.fuel};
    if (state.phase !== "waiting") throw Error("unexpected evaluator phase " + state.phase);
    const event = {tag:"request",id:state.ticket,name:state.name,args:decode(state.value),remaining:state.fuel};
    const tool = tools.get(event.name);
    source = "";
    signal = "deny";
    value = encode(null,"");
    let allowed = false;
    try { allowed = !!tool && tool.accepts(event.args) === true && await authorize(event) === true; }
    catch { continue; }
    if (allowed) {
      try {
        const reply = await tool.run(event.args);
        if (tool.returns(reply) === true) {
          value = encode(reply,"reply" + state.ticket);
          signal = "grant";
        }
      } catch { return {tag:"failed",code:"host-tool",offset:null,remaining:state.fuel}; }
    }
  }
}
