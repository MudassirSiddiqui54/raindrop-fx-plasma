// The subset of zogra-renderer vector operations used by the upstream simulator.
class Vector2 {
    constructor(x, y) { this.x = x; this.y = y; }
    clone() { return vec2(this.x, this.y); }
    plus(v) { this.x += v.x; this.y += v.y; return this; }
    mul(v) { this.x *= v.x; this.y *= v.y; return this; }
    static distanceSquared(a, b) { return (a.x - b.x) ** 2 + (a.y - b.y) ** 2; }
}
function vec2(x, y = x) { return new Vector2(x, y); }
vec2.zero = () => vec2(0);
function plus(a, b) { return vec2(a.x + b.x, a.y + b.y); }
function mul(a, b) {
    if (typeof b === 'number')
        return vec2(a.x * b, a.y * b);
    return vec2(a.x * b.x, a.y * b.y);
}
function div(a, b) { return vec2(a.x / b, a.y / b); }
function distance(a, b) { return Math.sqrt(Vector2.distanceSquared(a, b)); }

function createSimulation(width, height) {
    const options = {
        viewport: { min: vec2(0), size: vec2(width, height), xMin: 0, xMax: width },
        /* simulator defaults */
    };
    const simulation = new RaindropSimulator(options);
    let clock = 0;
    return function step(density, speed) {
        options.spawnInterval = [0.1 / density, 0.1 / density];
        const dt = 0.03 * speed;
        clock += dt;
        simulation.update({dt: dt, total: clock});

        // A depleted trail can produce a NaN size in the upstream simulator.
        // Keep invalid and destroyed instances out of the native draw buffer.
        const instances = [];
        for (const drop of simulation.raindrops) {
            if (!drop.destroied && Number.isFinite(drop.size.x) && Number.isFinite(drop.size.y))
                instances.push(drop.pos.x, drop.pos.y, drop.size.x, drop.size.y);
        }
        return instances;
    };
}
