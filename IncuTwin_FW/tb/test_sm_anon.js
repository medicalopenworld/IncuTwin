// Bebé sin registrar: termorregulación y/o fototerapia => hay bebé (spec: cuidado implica bebé).
// Sin datos registrados (baby_seq=0) el panel muestra "bebé dentro" pero sin nombre/peso/días.
// Si luego se registra, la estancia anónima adopta el baby_seq (sin cerrar y reabrir).
const fs = require('fs');
const assert = require('assert');
const fn = new Function('msg', 'metadata', 'msgType',
  fs.readFileSync(require('path').join(__dirname, 'itw_state_machine.js'), 'utf8'));

let state = null; let cs = {};
function step(msg, msgType, ts) {
  // nombre/peso de un bebé anterior siguen en los client attributes: no deben salir sin registro
  const md = Object.assign({ deviceName: 'IncuNest-327_1', SN: '327', ts: String(ts),
    ss_itw_show_name: 'true', cs_baby_name: 'Antiguo', cs_baby_weight_g: '999' }, cs);
  if (state) md.ss_itw_state = state;
  const out = fn(msg, md, msgType);
  state = out.find(o => o.metadata.itw_out === 'ITW_STATE').msg.itw_state;
  return {
    st: JSON.parse(state),
    panel: out.find(o => o.metadata.itw_out === 'ITW_PANEL').msg,
    broker: (out.find(o => o.metadata.itw_out === 'ITW_BROKER') || {}).msg,
    events: out.filter(o => o.metadata.itw_out === 'ITW_EVENT').map(o => o.msg),
  };
}
const S = 1000, M = 60 * S, H = 60 * M;
let t = Date.parse('2026-11-18T10:00:00Z');

// 1) solo fototerapia, sin baby_seq: abre estancia anónima y publica en el broker
let r = step({ Control_active: false, Phototherapy_active: true, Air_temp: 26 }, 'POST_TELEMETRY_REQUEST', t);
assert.deepStrictEqual(r.events.map(e => e.event).filter(e => e !== 'heartbeat'), ['baby_in'], 'cuidado sin registro abre estancia');
assert.strictEqual(r.st.baby_state, 'in');
assert.strictEqual(r.st.stay_seq, 0);
assert.ok(/^327:0-\d+$/.test(r.st.stay_id), 'stay_id anónimo único: ' + r.st.stay_id);
assert.strictEqual(r.events[0].payload.admitted_at, null);
assert.ok(r.broker, 'publica estado en el broker');
assert.strictEqual(r.broker.state, 'baby');
assert.strictEqual(r.broker.baby, 'in');
assert.deepStrictEqual(r.broker.treatments, ['phototherapy']);
assert.strictEqual(r.broker.name, undefined, 'sin registro no sale el nombre');
assert.strictEqual(r.broker.weight_g, undefined);
assert.strictEqual(r.broker.age_d, undefined);
assert.strictEqual(r.panel.baby, 'in');
assert.strictEqual(r.panel.name, '');
const anonId = r.st.stay_id;

// 2) solo termorregulación: sigue dentro, sin eventos de estancia nuevos
r = step({ Control_active: true, Control_mode: 'AIR', Temp_desired: 36, Air_temp: 30, Phototherapy_active: false },
  'POST_TELEMETRY_REQUEST', t + 1 * M);
assert.ok(!r.events.some(e => e.event === 'baby_in' || e.event === 'baby_out'));
assert.strictEqual(r.st.baby_state, 'in');

// 3) la enfermera registra al bebé: se adopta el seq, misma estancia, ya sale el nombre
cs = { cs_baby_seq: '4', cs_baby_admission_epoch: String(Math.floor((t + 2 * M) / 1000)), cs_baby_name: 'Nuevo', cs_baby_weight_g: '1800' };
step({ baby_seq: 4, baby_admission_epoch: Math.floor((t + 2 * M) / 1000) }, 'POST_ATTRIBUTES_REQUEST', t + 2 * M);
r = step({ Control_active: true, Temp_desired: 36, Air_temp: 31, Phototherapy_active: false }, 'POST_TELEMETRY_REQUEST', t + 2 * M + 5 * S);
assert.ok(!r.events.some(e => e.event === 'baby_in' || e.event === 'baby_out'), 'adoptar no cierra ni reabre');
assert.strictEqual(r.st.stay_seq, 4);
assert.strictEqual(r.st.stay_id, anonId, 'conserva el stay_id para no partir el historial');
assert.strictEqual(r.panel.name, 'Nuevo');

// 4) sin cuidado durante t_idle (6 h): cierra la estancia
step({ Control_active: false, Phototherapy_active: false }, 'POST_TELEMETRY_REQUEST', t + 1 * H);
r = step({ Control_active: false, Phototherapy_active: false }, 'POST_TELEMETRY_REQUEST', t + 7 * H + 1 * M);
assert.deepStrictEqual(r.events.filter(e => e.event === 'baby_out').map(e => e.payload.reason), ['session_ended']);
assert.strictEqual(r.st.baby_state, 'out');

// 5) estado previo ya guardado sin bebé (como 327_1 al activar): el siguiente cuidado abre estancia
state = null; cs = {};
step({ Control_active: false, Phototherapy_active: false }, 'POST_TELEMETRY_REQUEST', t);
r = step({ Control_active: false, Phototherapy_active: true }, 'POST_TELEMETRY_REQUEST', t + 5 * S);
assert.deepStrictEqual(r.events.map(e => e.event).filter(e => e !== 'heartbeat'), ['baby_in']);
assert.strictEqual(r.broker.baby, 'in');

// ---- reapertura (una estancia sin registro cerrada no se reabre) ----
// Una estancia sin registro siempre lleva seq 0: si se reabriera como las registradas (mismo seq en
// menos de 24 h), el siguiente bebé de la incubadora heredaría el stay_id, la identidad y los
// contadores del anterior. Por defecto no se reabre; itw_t_reopen_anon_min da una ventana en minutos.
function incubator(sn, extraMd) {
  const inc = { state: null, cs: {}, t: Date.parse('2026-12-01T08:00:00Z') };
  inc.step = (msg, msgType, dt) => {
    inc.t += dt === undefined ? 5 * S : dt;
    const md = Object.assign({ deviceName: 'IncuNest-' + sn, SN: sn, ts: String(inc.t) }, extraMd || {});
    for (const k in inc.cs) md['cs_' + k] = String(inc.cs[k]);
    if (inc.state) md.ss_itw_state = inc.state;
    const out = fn(msg, md, msgType);
    if (msgType === 'POST_ATTRIBUTES_REQUEST') Object.assign(inc.cs, msg); // TB los guarda después
    inc.state = out.find(o => o.metadata.itw_out === 'ITW_STATE').msg.itw_state;
    inc.st = JSON.parse(inc.state);
    inc.attrs = out.find(o => o.metadata.itw_out === 'ITW_STATE').msg;
    inc.panel = out.find(o => o.metadata.itw_out === 'ITW_PANEL').msg;
    inc.broker = (out.find(o => o.metadata.itw_out === 'ITW_BROKER') || {}).msg;
    inc.events = out.filter(o => o.metadata.itw_out === 'ITW_EVENT').map(o => o.msg);
    inc.stayEvents = inc.events.map(e => e.event).filter(e => e !== 'heartbeat');
    return inc;
  };
  inc.tele = (m, dt) => inc.step(m, 'POST_TELEMETRY_REQUEST', dt);
  inc.care = (dt) => inc.tele({ Control_active: false, Phototherapy_active: true }, dt);
  // se apagan los cuidados y pasa t_idle: la estancia se cierra con session_ended
  inc.idleOut = (idleMin) => {
    inc.tele({ Control_active: false, Phototherapy_active: false }, 30 * M);
    inc.tele({ Control_active: false, Phototherapy_active: false }, idleMin * M);
    assert.deepStrictEqual(inc.events.filter(e => e.event === 'baby_out').map(e => e.payload.reason), ['session_ended']);
    assert.strictEqual(inc.st.baby_state, 'out');
    return inc;
  };
  // minutos acumulados de la estancia que se acaba de cerrar (en producción llegan de cs_baby_*)
  inc.setCounters = (thermo, photo) => {
    const s = JSON.parse(inc.state); s.thermo_min = thermo; s.photo_min = photo; inc.state = JSON.stringify(s);
  };
  return inc;
}
const ANON = /^327:0-\d+$/;
const IDLE = { ss_itw_t_idle_min: '120' }; // el valor de las IncuNest sin registro desde el 29-nov

// 6) cerrada por session_ended y cuidado a los pocos minutos: es otro bebé, no vuelve el anterior
let a = incubator('327', IDLE).care();
const first = { stay: a.st.stay_id, alias: a.attrs.itw_baby_alias };
assert.ok(ANON.test(first.stay));
a.idleOut(120);
assert.strictEqual(a.broker.stay_id, undefined, 'cerrada: el broker ya no lleva stay_id');
a.setCounters(77, 33);
a.care(5 * M);
assert.deepStrictEqual(a.stayEvents, ['baby_in'], 'estancia nueva: baby_in, no baby_back');
assert.ok(ANON.test(a.st.stay_id));
assert.notStrictEqual(a.st.stay_id, first.stay, 'stay_id nuevo');
assert.strictEqual(a.events[0].stay_id, a.st.stay_id);
assert.strictEqual(a.events[0].payload.away_min, undefined);
assert.strictEqual(a.events[0].payload.admitted_at, null);
assert.strictEqual(a.broker.stay_id, a.st.stay_id, 'el panel recibe la estancia nueva');
assert.strictEqual(a.st.in_since, a.t, 'la estancia empieza ahora');
assert.deepStrictEqual([a.st.thermo_min, a.st.photo_min, a.st.kangaroo_count], [0, 0, 0], 'contadores a cero');
assert.strictEqual(a.st.id.stay, a.st.stay_id, 'identidad nueva, del stay_id nuevo');
assert.notStrictEqual(a.attrs.itw_baby_alias, first.alias, 'dos bebés seguidos no comparten apodo');
assert.strictEqual(a.events[0].payload.alias, a.attrs.itw_baby_alias);

// 7) lo mismo muchas horas después (antes se reabría hasta 24 h)
a.idleOut(120);
const second = a.st.out_stay_id;
a.care(20 * H);
assert.deepStrictEqual(a.stayEvents, ['baby_in']);
assert.notStrictEqual(a.st.stay_id, second);
assert.notStrictEqual(a.st.stay_id, first.stay);

// 8) telemetría atrasada (ts anterior al cierre) tampoco reabre con la ventana a 0
a = incubator('327', IDLE).care();
const late = a.st.stay_id;
a.idleOut(120);
a.care(-10 * M);
assert.deepStrictEqual(a.stayEvents, ['baby_in']);
assert.notStrictEqual(a.st.stay_id, late);

// 9) valores que no son un número de minutos válido: como 0, no se reabre
['', 'x', '-30', '0'].forEach(v => {
  const b = incubator('327', Object.assign({ ss_itw_t_reopen_anon_min: v }, IDLE)).care();
  const id = b.st.stay_id;
  b.idleOut(120).care(5 * M);
  assert.deepStrictEqual(b.stayEvents, ['baby_in'], 'itw_t_reopen_anon_min=' + JSON.stringify(v));
  assert.notStrictEqual(b.st.stay_id, id);
});

// 10) con itw_t_reopen_anon_min = 30: dentro de la ventana se reabre la misma estancia...
a = incubator('327', Object.assign({ ss_itw_t_reopen_anon_min: '30' }, IDLE)).care();
const kept = { stay: a.st.stay_id, alias: a.attrs.itw_baby_alias, sex: a.broker.sex };
a.idleOut(120);
a.setCounters(77, 33);
a.care(20 * M);
assert.deepStrictEqual(a.stayEvents, ['baby_back'], 'dentro de la ventana vuelve el mismo');
assert.strictEqual(a.events[0].payload.away_min, 20);
assert.strictEqual(a.st.stay_id, kept.stay, 'mismo stay_id');
assert.strictEqual(a.broker.stay_id, kept.stay);
assert.deepStrictEqual([a.st.thermo_min, a.st.photo_min], [77, 33], 'conserva los minutos acumulados');
assert.deepStrictEqual([a.attrs.itw_baby_alias, a.broker.sex], [kept.alias, kept.sex], 'misma identidad');
// ...y fuera de ella (justo en el límite ya cuenta como fuera) es una estancia nueva
a.idleOut(120);
a.care(30 * M);
assert.deepStrictEqual(a.stayEvents, ['baby_in'], 'fuera de la ventana es otro bebé');
assert.ok(ANON.test(a.st.stay_id));
assert.notStrictEqual(a.st.stay_id, kept.stay);
assert.strictEqual(a.st.in_since, a.t);

// 11) con registro (seq > 0) no cambia nada: el mismo baby_seq se reabre durante 24 h, y la
// ventana de las estancias sin registro no le afecta
['0', '30'].forEach(anonWin => {
  const b = incubator('327', { ss_itw_t_reopen_anon_min: anonWin });
  b.step({ baby_seq: 4, baby_admission_epoch: Math.floor(b.t / 1000) }, 'POST_ATTRIBUTES_REQUEST');
  b.tele({ Control_active: true, Control_mode: 'AIR', Temp_desired: 36, Air_temp: 30, Phototherapy_active: false });
  assert.deepStrictEqual(b.stayEvents, ['baby_in']);
  assert.strictEqual(b.st.stay_id, '327:4');
  const reg = { alias: b.attrs.itw_baby_alias, sex: b.broker.sex };
  b.idleOut(360);                                    // t_idle por defecto: 6 h
  b.tele({ Control_active: true, Air_temp: 33 }, 10 * H);
  assert.deepStrictEqual(b.stayEvents, ['baby_back'], 'registrada: se reabre dentro de 24 h');
  assert.strictEqual(b.events[0].payload.away_min, 600);
  assert.strictEqual(b.st.stay_id, '327:4');
  assert.deepStrictEqual([b.attrs.itw_baby_alias, b.broker.sex], [reg.alias, reg.sex]);
  b.idleOut(360);
  b.tele({ Control_active: true, Air_temp: 33 }, 24 * H);
  assert.deepStrictEqual(b.stayEvents, ['baby_in'], 'registrada: pasadas 24 h es un ingreso');
  assert.strictEqual(b.st.stay_id, '327:4');
  assert.strictEqual(b.st.in_since, b.t);
});

// 12) «con sus papás» no cambia: del canguro se vuelve con baby_back a la misma estancia
a = incubator('327');
a.step({ baby_seq: 4, baby_admission_epoch: Math.floor(a.t / 1000) }, 'POST_ATTRIBUTES_REQUEST');
a.tele({ Control_active: true, Control_mode: 'AIR', Temp_desired: 36, Air_temp: 30, Phototherapy_active: false });
const before = { alias: a.attrs.itw_baby_alias, since: a.st.in_since };
a.tele({ Control_active: false, Phototherapy_active: false }, 30 * M);
a.tele({ baby_seq: 4, baby_kangaroo_event: 1, baby_kangaroo_count: 1 });
assert.deepStrictEqual(a.stayEvents, ['baby_parents']);
assert.strictEqual(a.panel.baby, 'parents');
a.tele({ Control_active: true, Air_temp: 34 }, 42 * M);
assert.deepStrictEqual(a.stayEvents, ['baby_back']);
assert.strictEqual(a.events[0].payload.away_min, 42);
assert.strictEqual(a.st.stay_id, '327:4');
assert.strictEqual(a.st.in_since, before.since);
assert.strictEqual(a.attrs.itw_baby_alias, before.alias);
assert.strictEqual(a.panel.baby, 'in');

// 13) estancia que empezó sin registro y se registró después (conserva su stay_id SN:0-<epoch>):
// al reabrirse dentro de 24 h sigue siendo la misma, no pasa a llamarse SN:<baby_seq>
a = incubator('327', IDLE).care();
const adopted = { stay: a.st.stay_id, alias: a.attrs.itw_baby_alias, sex: a.broker.sex };
assert.ok(ANON.test(adopted.stay));
a.step({ baby_seq: 4, baby_admission_epoch: Math.floor(a.t / 1000) }, 'POST_ATTRIBUTES_REQUEST');
a.care();
assert.strictEqual(a.st.stay_seq, 4, 'la estancia adopta el baby_seq');
assert.strictEqual(a.st.stay_id, adopted.stay);
a.idleOut(120);
assert.strictEqual(a.st.out_stay_id, adopted.stay);
a.care(3 * H);
assert.deepStrictEqual(a.stayEvents, ['baby_back'], 'registrada: se reabre dentro de 24 h');
assert.strictEqual(a.events[0].stay_id, adopted.stay, 'baby_back lleva el stay_id de la estancia que vuelve');
assert.strictEqual(a.st.stay_id, adopted.stay, 'mismo stay_id al reabrir');
assert.strictEqual(a.broker.stay_id, adopted.stay, 'el panel sigue con la misma estancia');
assert.deepStrictEqual([a.attrs.itw_baby_alias, a.broker.sex], [adopted.alias, adopted.sex], 'misma identidad');
assert.strictEqual(a.events[0].payload.alias, adopted.alias);
// pasadas 24 h ya es un ingreso: estancia nueva, con el stay_id del registro
a.idleOut(120);
a.care(24 * H);
assert.deepStrictEqual(a.stayEvents, ['baby_in']);
assert.strictEqual(a.st.stay_id, '327:4');
// un estado guardado antes de existir out_stay_id reabre con SN:<baby_seq>, como hasta ahora
a.idleOut(120);
const old = JSON.parse(a.state); delete old.out_stay_id; a.state = JSON.stringify(old);
a.care(3 * H);
assert.deepStrictEqual(a.stayEvents, ['baby_back']);
assert.strictEqual(a.st.stay_id, '327:4');

console.log('test_sm_anon OK');
