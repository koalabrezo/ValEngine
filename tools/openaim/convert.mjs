// Turns the training modes of Open aim into .drill files (src/game/drills/fight_plan.h).
//   node tools/openaim/convert.mjs <open-aim folder> <drills folder> [part of the name]
// Open aim: metres, Y up, forward = (-sin yaw, -cos yaw) in (x, z). Here: cm, Z up, forward = (cos yaw, sin yaw) in (x, y), with
// x = -z and y = x of Open aim (found by trying every way of turning it on the real floor of Ascent: no other one fits).
import fs from 'node:fs';
import path from 'node:path';

const [from, to, only = ''] = process.argv.slice(2);
if (!from || !to) throw new Error('convert.mjs <open-aim folder> <drills folder> [part of the name]');
const MAPS = { ascent: 'Ascent', split: 'Bonsai', haven: 'Triad', bind: 'Duality', icebox: 'Port', fracture: 'Canyon', pearl: 'Pitt', lotus: 'Jam',
    sunset: 'Juliett', abyss: 'Infinity', corrode: 'Rook', summit: 'Plummet' };
const MODES = { 'angle-trainer': ['Angle Trainer', 'attack'], defender: ['Defender', 'defense'], 'post-plant': ['Post-plant', 'attack'], retake: ['Retake', 'attack'],
    quickfire: ['Quickfire', 'attack'], blitz: ['Blitz', 'defense'], duels: ['Duels', 'attack'], repeek: ['Repeek', 'attack'], waves: ['Waves', 'defense'] };
const KNIFE = 6.75, RIFLE = 5.4;  // m/s

const n = (v, d = 1) => String(+(+v).toFixed(d));
const at = (p) => Array.isArray(p) ? at({ x: p[0], y: p[1], z: p[2] }) : `${n(-p.z * 100)} ${n(p.x * 100)} ${n(p.y * 100)}`;
const turn = (yaw) => n(-yaw, 4);
const pair = (v) => Array.isArray(v) ? v : [v || 0, v || 0];

const named = (p) => (p.stage || p.name).replace(/ShooterTeamStart_(Attacker|Defender)\d*/g, '$1 Spawn');
// As FightPlan::choices: the groups with the same name are one.
const choices = (plans) => new Set(plans.filter((p, i) => p.g === 1 || !i).map(named)).size;

function convert(doc, title, side, map) {
    const w = doc.waves, actors = new Map(doc.actors.map((a) => [a.id, a])), senders = new Map(doc.dispatchers.map((d) => [d.id, d]));
    const out = ['fights 1', `title ${title}`, `map ${map}`, `side ${side}`, `count ${choices(w.plans)}`, `order ${w.order === 'sequence' ? 'sequence' : 'shuffle'}`,
        `first ${n(w.first, 2)}`, `spacing ${n(w.spacing, 2)}`];
    if (w.freeze) out.push('freeze');
    if (w.learn) out.push('learn');
    if (w.rush) out.push(`reach ${n(w.rush.reach * 100)}`);
    let group = 0, start = doc.playerSpawn, lost = 0;
    for (const p of w.plans) {
        if (p.g === 1 || !group) group++;
        if (p.spawn) start = p.spawn;
        out.push(`fight ${n(p.gap, 2)} ${at(start.position)} ${turn(start.yaw)} ${group}`, `name ${named(p)}`);
        if (p.trail?.length > 1) out.push(`trail ${p.trail.map(at).join(' ')}`);
        const place = new Map(p.bots.map((b, i) => [b.d, i]));
        for (const b of p.bots) {
            const d = senders.get(b.d), [lo, hi] = pair(b.at), delay = pair(d.spawnDelay);
            const again = d.interval?.[1] > 0 ? d.interval : b.again;
            const after = b.tr ?? d.tradeD, cross = (r) => actors.get(r.templateId).behaviors.find((q) => q.kind === 'cross');
            const speed = cross(d.routes[0])?.speed ?? RIFLE;
            if (after !== undefined && !(place.get(after) < place.get(b.d))) lost++;
            out.push(['bot', b.held ? 1 : 0, n(lo, 2), n(hi, 2), n(b.chance ?? 1, 2), place.get(after) ?? -1, n(delay[0], 2), n(delay[1], 2), b.n ?? 1, n(again[0], 2), n(again[1], 2),
                place.get(b.with) ?? -1, speed > RIFLE ? n(speed / KNIFE, 3) : 0].join(' '));
            for (const r of d.routes) {
                const c = cross(r);
                if (!c) { out.push(`way ${at(r.at)} 0`); continue; }
                const waits = new Map((c.pauses || []).map((q) => [q.at, q.wait]));
                out.push(`way ${c.waypoints.map((q, i) => `${at(q)} ${i + 1 < c.waypoints.length ? n(waits.get(i) || 0, 2) : 0}`).join(' ')}`);
            }
        }
    }
    if (lost) console.warn(`  ${map} ${title}: ${lost} trades on a bot that comes later`);
    return out.join('\n') + '\n';
}

fs.mkdirSync(to, { recursive: true });
let files = 0, fights = 0;
for (const [name, map] of Object.entries(MAPS))
    for (const [mode, [title, side]] of Object.entries(MODES)) {
        const id = `${name}-${mode}`, file = path.join(from, 'scenarios', `${id}.json`);
        if (!id.includes(only)) continue;
        if (!fs.existsSync(file)) { console.warn(`missing ${id}`); continue; }
        let doc = JSON.parse(fs.readFileSync(file, 'utf8')).scene.doc;
        if (typeof doc === 'string') doc = JSON.parse(doc);
        fs.writeFileSync(path.join(to, `${id}.drill`), convert(doc, title, side, map));
        files++;
        fights += doc.waves.plans.length;
    }
console.log(`${files} modes, ${fights} fights`);
