export class Game {
    __destroy_into_raw() {
        const ptr = this.__wbg_ptr;
        this.__wbg_ptr = 0;
        GameFinalization.unregister(this);
        return ptr;
    }
    free() {
        const ptr = this.__destroy_into_raw();
        wasm.__wbg_game_free(ptr, 0);
    }
    /**
     * @returns {number}
     */
    frames() {
        const ret = wasm.game_frames(this.__wbg_ptr);
        return ret >>> 0;
    }
    /**
     * A fight against CPU `level` with the player's ranks (`tiers.len() == KINDS`).
     * @param {number} level
     * @param {Uint8Array} tiers
     * @param {number} seed
     */
    constructor(level, tiers, seed) {
        const ptr0 = passArray8ToWasm0(tiers, wasm.__wbindgen_malloc);
        const len0 = WASM_VECTOR_LEN;
        const ret = wasm.game_new(level, ptr0, len0, seed);
        this.__wbg_ptr = ret;
        GameFinalization.register(this, this.__wbg_ptr, this);
        return this;
    }
    /**
     * @returns {boolean}
     */
    over() {
        const ret = wasm.game_over(this.__wbg_ptr);
        return ret !== 0;
    }
    /**
     * 1 won, 0 lost or draw, -1 still fighting.
     * @returns {number}
     */
    result() {
        const ret = wasm.game_result(this.__wbg_ptr);
        return ret;
    }
    /**
     * Flat snapshot, floats in stage units: see `LAYOUT` for the field order.
     * @returns {Float32Array}
     */
    snapshot() {
        const ret = wasm.game_snapshot(this.__wbg_ptr);
        var v1 = getArrayF32FromWasm0(ret[0], ret[1]).slice();
        wasm.__wbindgen_free(ret[0], ret[1] * 4, 4);
        return v1;
    }
    /**
     * Step one frame; true while the fight is on.
     * @param {boolean} button_down
     * @returns {boolean}
     */
    step(button_down) {
        const ret = wasm.game_step(this.__wbg_ptr, button_down);
        return ret !== 0;
    }
}
if (Symbol.dispose) Game.prototype[Symbol.dispose] = Game.prototype.free;

/**
 * True once every rank of every kind is bought: Corruption is open.
 * @param {Uint8Array} tiers
 * @returns {boolean}
 */
export function can_corrupt(tiers) {
    const ptr0 = passArray8ToWasm0(tiers, wasm.__wbindgen_malloc);
    const len0 = WASM_VECTOR_LEN;
    const ret = wasm.can_corrupt(ptr0, len0);
    return ret !== 0;
}

/**
 * The last level with its own brain (9, the Champion).
 * @returns {number}
 */
export function champion() {
    const ret = wasm.champion();
    return ret;
}

/**
 * What a payout is worth after `corruption` corruptions, in percent (100, 200, ...).
 * @param {number} corruption
 * @returns {number}
 */
export function corruption_percent(corruption) {
    const ret = wasm.corruption_percent(corruption);
    return ret;
}

/**
 * Cost of the next rank, or 0 at the top.
 * @param {number} kind
 * @param {number} tier
 * @returns {number}
 */
export function cost(kind, tier) {
    const ret = wasm.cost(kind, tier);
    return ret;
}

/**
 * Percent the player starts a fight at on `level` (the Evil hours hurt on the way in).
 * @param {number} level
 * @returns {number}
 */
export function hurt(level) {
    const ret = wasm.hurt(level);
    return ret;
}

/**
 * @returns {number}
 */
export function kinds() {
    const ret = wasm.kinds();
    return ret >>> 0;
}

/**
 * Snapshot layout: header, then 13 per fighter (2), then 3 per projectile (4).
 * @returns {string}
 */
export function layout() {
    let deferred1_0;
    let deferred1_1;
    try {
        const ret = wasm.layout();
        deferred1_0 = ret[0];
        deferred1_1 = ret[1];
        return getStringFromWasm0(ret[0], ret[1]);
    } finally {
        wasm.__wbindgen_free(deferred1_0, deferred1_1, 1);
    }
}

/**
 * Rungs on the ladder (15: CPU 1..=9, then the Evil hours).
 * @returns {number}
 */
export function levels() {
    const ret = wasm.levels();
    return ret;
}

/**
 * @returns {number}
 */
export function max_tier() {
    const ret = wasm.max_tier();
    return ret;
}

/**
 * The measured win chance (permille) of the default thumb at a uniform rank: the "odds" shown
 * on the ladder before the player has their own record at a level.
 * @param {number} tier
 * @param {number} level
 * @returns {number}
 */
export function measured_odds(tier, level) {
    const ret = wasm.measured_odds(tier, level);
    return ret >>> 0;
}

/**
 * Ranks bought of the ranks there are: "32 of 40".
 * @param {Uint8Array} tiers
 * @returns {number}
 */
export function ranks_bought(tiers) {
    const ptr0 = passArray8ToWasm0(tiers, wasm.__wbindgen_malloc);
    const len0 = WASM_VECTOR_LEN;
    const ret = wasm.ranks_bought(ptr0, len0);
    return ret >>> 0;
}

/**
 * @returns {number}
 */
export function ranks_total() {
    const ret = wasm.ranks_total();
    return ret >>> 0;
}

/**
 * Coins for one fight after `corruption` corruptions.
 * @param {number} level
 * @param {boolean} won
 * @param {number} streak
 * @param {number} corruption
 * @returns {number}
 */
export function reward(level, won, streak, corruption) {
    const ret = wasm.reward(level, won, streak, corruption);
    return ret;
}

/**
 * @param {number} k
 * @returns {string}
 */
export function upgrade_name(k) {
    let deferred1_0;
    let deferred1_1;
    try {
        const ret = wasm.upgrade_name(k);
        deferred1_0 = ret[0];
        deferred1_1 = ret[1];
        return getStringFromWasm0(ret[0], ret[1]);
    } finally {
        wasm.__wbindgen_free(deferred1_0, deferred1_1, 1);
    }
}

/**
 * @param {number} k
 * @returns {string}
 */
export function upgrade_pitch(k) {
    let deferred1_0;
    let deferred1_1;
    try {
        const ret = wasm.upgrade_pitch(k);
        deferred1_0 = ret[0];
        deferred1_1 = ret[1];
        return getStringFromWasm0(ret[0], ret[1]);
    } finally {
        wasm.__wbindgen_free(deferred1_0, deferred1_1, 1);
    }
}

/**
 * @param {number} k
 * @returns {string}
 */
export function upgrade_stat(k) {
    let deferred1_0;
    let deferred1_1;
    try {
        const ret = wasm.upgrade_stat(k);
        deferred1_0 = ret[0];
        deferred1_1 = ret[1];
        return getStringFromWasm0(ret[0], ret[1]);
    } finally {
        wasm.__wbindgen_free(deferred1_0, deferred1_1, 1);
    }
}
function __wbg_get_imports() {
    const import0 = {
        __proto__: null,
        __wbg___wbindgen_throw_41e9ee4f547fc59a: function(arg0, arg1) {
            throw new Error(getStringFromWasm0(arg0, arg1));
        },
        __wbindgen_init_externref_table: function() {
            const table = wasm.__wbindgen_externrefs;
            const offset = table.grow(4);
            table.set(0, undefined);
            table.set(offset + 0, undefined);
            table.set(offset + 1, null);
            table.set(offset + 2, true);
            table.set(offset + 3, false);
        },
    };
    return {
        __proto__: null,
        "./em_web_bg.js": import0,
    };
}

const GameFinalization = (typeof FinalizationRegistry === 'undefined')
    ? { register: () => {}, unregister: () => {} }
    : new FinalizationRegistry(ptr => wasm.__wbg_game_free(ptr, 1));

function getArrayF32FromWasm0(ptr, len) {
    ptr = ptr >>> 0;
    return getFloat32ArrayMemory0().subarray(ptr / 4, ptr / 4 + len);
}

let cachedFloat32ArrayMemory0 = null;
function getFloat32ArrayMemory0() {
    if (cachedFloat32ArrayMemory0 === null || cachedFloat32ArrayMemory0.byteLength === 0) {
        cachedFloat32ArrayMemory0 = new Float32Array(wasm.memory.buffer);
    }
    return cachedFloat32ArrayMemory0;
}

function getStringFromWasm0(ptr, len) {
    return decodeText(ptr >>> 0, len);
}

let cachedUint8ArrayMemory0 = null;
function getUint8ArrayMemory0() {
    if (cachedUint8ArrayMemory0 === null || cachedUint8ArrayMemory0.byteLength === 0) {
        cachedUint8ArrayMemory0 = new Uint8Array(wasm.memory.buffer);
    }
    return cachedUint8ArrayMemory0;
}

function passArray8ToWasm0(arg, malloc) {
    const ptr = malloc(arg.length * 1, 1) >>> 0;
    getUint8ArrayMemory0().set(arg, ptr / 1);
    WASM_VECTOR_LEN = arg.length;
    return ptr;
}

let cachedTextDecoder = new TextDecoder('utf-8', { ignoreBOM: true, fatal: true });
cachedTextDecoder.decode();
const MAX_SAFARI_DECODE_BYTES = 2146435072;
let numBytesDecoded = 0;
function decodeText(ptr, len) {
    numBytesDecoded += len;
    if (numBytesDecoded >= MAX_SAFARI_DECODE_BYTES) {
        cachedTextDecoder = new TextDecoder('utf-8', { ignoreBOM: true, fatal: true });
        cachedTextDecoder.decode();
        numBytesDecoded = len;
    }
    return cachedTextDecoder.decode(getUint8ArrayMemory0().subarray(ptr, ptr + len));
}

let WASM_VECTOR_LEN = 0;

let wasmModule, wasmInstance, wasm;
function __wbg_finalize_init(instance, module) {
    wasmInstance = instance;
    wasm = instance.exports;
    wasmModule = module;
    cachedFloat32ArrayMemory0 = null;
    cachedUint8ArrayMemory0 = null;
    wasm.__wbindgen_start();
    return wasm;
}

async function __wbg_load(module, imports) {
    if (typeof Response === 'function' && module instanceof Response) {
        if (!module.ok) {
            throw new Error(`failed to fetch Wasm: ${module.status} ${module.statusText} fetching '${module.url}'`);
        }

        if (typeof WebAssembly.instantiateStreaming === 'function') {
            try {
                return await WebAssembly.instantiateStreaming(module, imports);
            } catch (e) {
                const validResponse = expectedResponseType(module.type);

                if (validResponse && module.headers.get('Content-Type') !== 'application/wasm') {
                    console.warn("`WebAssembly.instantiateStreaming` failed because your server does not serve Wasm with `application/wasm` MIME type. Falling back to `WebAssembly.instantiate` which is slower. Original error:\n", e);

                } else { throw e; }
            }
        }

        const bytes = await module.arrayBuffer();
        return await WebAssembly.instantiate(bytes, imports);
    } else {
        const instance = await WebAssembly.instantiate(module, imports);

        if (instance instanceof WebAssembly.Instance) {
            return { instance, module };
        } else {
            return instance;
        }
    }

    function expectedResponseType(type) {
        switch (type) {
            case 'basic': case 'cors': case 'default': return true;
        }
        return false;
    }
}

function initSync(module) {
    if (wasm !== undefined) return wasm;


    if (module !== undefined) {
        if (Object.getPrototypeOf(module) === Object.prototype) {
            ({module} = module)
        } else {
            console.warn('using deprecated parameters for `initSync()`; pass a single object instead')
        }
    }

    const imports = __wbg_get_imports();
    if (!(module instanceof WebAssembly.Module)) {
        module = new WebAssembly.Module(module);
    }
    const instance = new WebAssembly.Instance(module, imports);
    return __wbg_finalize_init(instance, module);
}

async function __wbg_init(module_or_path) {
    if (wasm !== undefined) return wasm;


    if (module_or_path !== undefined) {
        if (Object.getPrototypeOf(module_or_path) === Object.prototype) {
            ({module_or_path} = module_or_path)
        } else {
            console.warn('using deprecated parameters for the initialization function; pass a single object instead')
        }
    }

    if (module_or_path === undefined) {
        module_or_path = new URL('em_web_bg.wasm', import.meta.url);
    }
    const imports = __wbg_get_imports();

    if (typeof module_or_path === 'string' || (typeof Request === 'function' && module_or_path instanceof Request) || (typeof URL === 'function' && module_or_path instanceof URL)) {
        module_or_path = fetch(module_or_path);
    }

    const { instance, module } = await __wbg_load(await module_or_path, imports);

    return __wbg_finalize_init(instance, module);
}

export { initSync, __wbg_init as default };
