const path = require('path');

async function main() {
    const modulePath = process.argv[2] || path.join(__dirname, '..', 'build-wasm', 'voicefx.js');
    const createVoicefx = require(path.resolve(modulePath));
    const mod = await createVoicefx();

    const version = mod.ccall('voicefx_version', 'string', [], []);
    const count = mod.ccall('voicefx_effect_count', 'number', [], []);
    console.log('voicefx', version, 'effects', count);

    const rate = 22050;
    const frames = rate * 2;
    const inPtr = mod._malloc(frames * 4);
    const outPtrPtr = mod._malloc(4);
    const outFramesPtr = mod._malloc(4);
    for (let i = 0; i < frames; i++) {
        mod.HEAPF32[(inPtr >> 2) + i] = 0.4 * Math.sin(2 * Math.PI * 220 * i / rate);
    }
    const rc = mod.ccall('voicefx_process', 'number',
        ['number', 'number', 'number', 'number', 'number', 'number', 'number'],
        [1003, inPtr, frames, rate, 0, outPtrPtr, outFramesPtr]);
    const outFrames = mod.HEAP32[outFramesPtr >> 2];
    const outPtr = mod.HEAP32[outPtrPtr >> 2];
    console.log('effect 1003 ->', rc === 0 ? outFrames + ' frames' : 'error ' + rc);

    if (outPtr) mod.ccall('voicefx_free', null, ['number'], [outPtr]);
    mod._free(outFramesPtr);
    mod._free(outPtrPtr);
    mod._free(inPtr);
}

main().catch((e) => { console.error(e); process.exit(1); });
