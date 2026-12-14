import { readFileSync, writeFileSync } from 'node:fs';
import { stripTypeScriptTypes } from 'node:module';

const upstream = new URL('../upstream/src/', import.meta.url);
const read = name => readFileSync(new URL(name + '.ts', upstream), 'utf8').replaceAll('\r\n', '\n');
const defaults = read('index').split('// Simulator options')[1].split('// Rendering options')[0]
    .split('\n').map(line => line.trim())
    .filter(line => line && !/^(canvas|width|height|background|viewport):/.test(line))
    .join('\n        ');
const files = ['utils', 'random', 'raindrop', 'spawner', 'simulator'];
const sources = files.map(name => read(name)
    .replace(/^import .*;\n/gm, '')
    .replace(/^export /gm, ''));

const adapter = readFileSync(new URL('simulation-adapter.js', import.meta.url), 'utf8');
let script = stripTypeScriptTypes(adapter.replace('/* simulator defaults */', defaults) + '\n' +
    sources.join('\n'), { mode: 'strip' });

// Qt's JavaScript engine supports classes but does not parse public class fields.
for (const name of ['RainDrop', 'Spawner', 'RaindropSimulator']) {
    const fieldsBeforeConstructor = new RegExp('(class ' + name + '\\s*\\{)([^{}]*?)(    constructor[^\n]*\n    \\{)');
    script = script.replace(fieldsBeforeConstructor, (_, start, fields, constructor) => {
        const assignments = fields.split('\n').map(line => line.trim()).filter(Boolean)
            .map(line => {
                const match = line.match(/^(\w+)\s*(=\s*.+)?;$/);
                if (!match)
                    throw new Error('Unexpected upstream field: ' + line);
                return '        this.' + match[1] + (match[2] ? ' ' + match[2] : ' = undefined') + ';\n';
            }).join('');
        return start + '\n' + constructor + '\n' + assignments.trimEnd();
    });
}
writeFileSync(process.argv[2], '// Port of raindrop-fx, copyright 2021 SardineFish (MIT).\n' + script);
