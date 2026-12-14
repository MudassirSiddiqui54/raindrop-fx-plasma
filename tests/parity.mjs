import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import vm from 'node:vm';

const simulation = readFileSync(process.argv[2], 'utf8');
const bundleBytes = readFileSync(process.argv[3]);
const digest = createHash('sha1').update('blob ' + bundleBytes.length + '\0').update(bundleBytes).digest('hex');
assert.equal(digest, '9daa415a47cc7b9b7d92455ed0f26bc075bc2104');
const bundle = bundleBytes.toString().replace('return Di();})();', 'return { Simulator: ar, Vector: m, Rect: fe };})();');

function context() {
    const sandbox = vm.createContext({
        WebGL2RenderingContext: new Proxy({}, { get: () => 1 }),
        WebGLRenderingContext: new Proxy({}, { get: () => 1 }),
    });
    vm.runInContext('let rng = 9241; Math.random = () => ((rng = (Math.imul(1664525, rng) + 1013904223) >>> 0) / 4294967296);', sandbox);
    return sandbox;
}

for (const [width, height] of [[640, 360], [1920, 1080]]) {
    const upstreamContext = context();
    vm.runInContext(bundle, upstreamContext);
    const upstream = upstreamContext.RaindropFX;

    const localContext = context();
    vm.runInContext(simulation, localContext);
    const defaultsSource = simulation.match(/const options = \{([\s\S]*?)\n    \};/)[1];
    const defaults = vm.runInContext(`(function(width, height) { return {${defaultsSource}}; })`, localContext)(width, height);
    defaults.viewport = new upstream.Rect(upstream.Vector.zero(), upstream.Vector(width, height));
    const simulator = new upstream.Simulator(defaults);
    const advance = localContext.createSimulation(width, height);

    let clock = 0;
    for (let frame = 0; frame < 650; frame++) {
        clock += 0.03;
        simulator.update({ dt: 0.03, total: clock });
        const expected = Array.from(simulator.raindrops)
            .filter(drop => !drop.destroied && Number.isFinite(drop.size.x) && Number.isFinite(drop.size.y))
            .flatMap(drop => [drop.pos.x, drop.pos.y, drop.size.x, drop.size.y]);
        assert.deepEqual(Array.from(advance(1, 1)), expected, `${width}×${height}, frame ${frame}`);
    }
    console.log(`650 frames of drop positions and dimensions exactly matched upstream at ${width}×${height}.`);
}
