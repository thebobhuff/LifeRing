const screen = document.querySelector("#screen");
const bezel = document.querySelector("#bezel");
const press = document.querySelector("#press");
const dialHelp = document.querySelector("#knob-help");
const profile = document.querySelector("#board");
const touch = document.querySelector("#touch");
const reset = document.querySelector("#reset");
const peer = document.querySelector("#peer");
const brightness = document.querySelector("#brightness");
const radio = document.querySelector("#radio");
const serial = document.querySelector("#serial");
const status = document.querySelector("#status");
const ctx = screen.getContext("2d");
const image = ctx.createImageData(screen.width, screen.height);
const rgba = image.data;
for (let y = 0; y < screen.height; y++) {
    for (let x = 0; x < screen.width; x++) {
        const radius = Math.hypot(x - 239.5, y - 239.5);
        rgba[(y * screen.width + x) * 4 + 3] = Math.min(1, Math.max(0, 240.5 - radius)) * 255;
    }
}

const address = new URL(location.href);
const unit = address.searchParams.get("unit") ?? "main";
const boardModules = {
    crowpanel21: () => import("./boards/crowpanel21.mjs"),
    viewe21: () => import("./boards/viewe21.mjs"),
};
profile.value = address.searchParams.get("board") === "viewe21" ? "viewe21" : "crowpanel21";
const id = crypto.getRandomValues(new Uint32Array(1))[0] || 1;
const sessionStores = new Map();

let firmware;
let channel;
let frameRequest;
let rotation = 0;
let buttonEdges = [];
let touchSamples = [];
let lastTouchSample = -Infinity;
let touchPointer = null;
let knobPointer = null;
let angle, angleRemainder;

function appendLog(line) {
    if (line) serial.textContent += line + "\n";
    serial.scrollTop = serial.scrollHeight;
}

function closeRadio() {
    channel?.close();
    channel = undefined;
    radio.textContent = "Off";
}

function makeBridge(board) {
    const storeKey = "lifering-esp32:" + board + ":" + unit;
    return {
        read() {
            if (sessionStores.has(storeKey)) return sessionStores.get(storeKey);
            try {
                const data = localStorage.getItem(storeKey);
                return data ? Uint8Array.from(atob(data), character => character.charCodeAt(0)) : null;
            } catch {
                return null;
            }
        },
        write(bytes) {
            try {
                localStorage.setItem(storeKey, btoa(String.fromCharCode(...bytes)));
                sessionStores.delete(storeKey);
                return true;
            } catch {
                sessionStores.set(storeKey, bytes.slice());
                status.textContent = "Firmware running · Browser storage unavailable";
                return false;
            }
        },
        radioOpen() {
            try {
                channel = new BroadcastChannel("lifering-virtual-esp-now-channel-1");
            } catch {
                radio.textContent = "Unavailable";
                return 0;
            }
            channel.onmessage = ({ data }) => {
                if (!firmware || !(data instanceof Uint8Array) || data.length > 250) return;
                firmware.HEAPU8.set(data, firmware._lr_emulator_packet());
                firmware._lr_emulator_receive(data.length);
            };
            radio.textContent = "On · Browser channel 1";
            return 1;
        },
        radioClose: closeRadio,
        radioSend(bytes) { channel?.postMessage(bytes); },
    };
}

function paint(frame, duty) {
    const offset = frame >>> 1;
    const pixels = firmware.HEAPU16.subarray(offset, offset + screen.width * screen.height);
    const light = duty / 255;
    for (let i = 0, j = 0; i < pixels.length; i++, j += 4) {
        const pixel = pixels[i];
        const red = pixel >> 11;
        const green = (pixel >> 5) & 63;
        const blue = pixel & 31;
        rgba[j] = ((red << 3) | (red >> 2)) * light;
        rgba[j + 1] = ((green << 2) | (green >> 4)) * light;
        rgba[j + 2] = ((blue << 3) | (blue >> 2)) * light;
    }
    ctx.putImageData(image, 0, 0);
}

async function boot() {
    if (reset.disabled) return;
    cancelAnimationFrame(frameRequest);
    closeRadio();
    firmware = undefined;
    buttonEdges = [];
    touchSamples = [];
    lastTouchSample = -Infinity;
    touchPointer = knobPointer = null;
    rotation = 0;
    bezel.style.setProperty("--rotation", "0deg");
    press.classList.remove("active");
    ctx.clearRect(0, 0, screen.width, screen.height);
    serial.textContent = "";
    brightness.textContent = "—";
    status.textContent = "Starting firmware…";
    reset.disabled = profile.disabled = touch.disabled = true;
    const board = profile.value;
    press.disabled = true;
    dialHelp.textContent = board === "viewe21" ?
        "Drag the bezel, scroll, or use the arrow keys. This board profile has no configured knob switch." :
        "Drag the bezel, scroll, or use the arrow keys. Hold the knob button or Enter to go back.";
    address.searchParams.set("board", board);
    history.replaceState(null, "", address);
    const peerURL = new URL(address);
    peerURL.searchParams.set("unit", "peer-" + crypto.randomUUID().slice(0, 8));
    peer.href = peerURL;

    try {
        const { default: createFirmware } = await boardModules[board]();
        firmware = await createFirmware({
            board: makeBridge(board),
            print: appendLog,
            printErr: appendLog,
        });
        firmware._lr_emulator_boot(id, touch.checked);
        press.disabled = board === "viewe21";
        const started = performance.now();
        let previousDuty;
        let frameBuffer;
        function step(now) {
            if (buttonEdges.length) firmware._lr_emulator_button(buttonEdges.shift());
            if (touchSamples.length && now - lastTouchSample >= 20) {
                const { x, y, down } = touchSamples.shift();
                firmware._lr_emulator_touch(x, y, down);
                lastTouchSample = now;
            }
            firmware._lr_emulator_step(Math.max(0, now - started));
            const duty = firmware._lr_emulator_backlight();
            const dutyChanged = duty !== previousDuty;
            if (dutyChanged) {
                previousDuty = duty;
                brightness.textContent = Math.ceil(duty / 255 * 100) + "%";
            }
            const frame = firmware._lr_emulator_frame();
            if (frame) frameBuffer = frame;
            if (frameBuffer && (frame || dutyChanged)) paint(frameBuffer, duty);
            frameRequest = requestAnimationFrame(step);
        }
        status.textContent = "Firmware running";
        frameRequest = requestAnimationFrame(step);
    } catch (error) {
        closeRadio();
        firmware = undefined;
        status.textContent = "Firmware could not start";
        appendLog(String(error));
    } finally {
        reset.disabled = profile.disabled = touch.disabled = false;
    }
}

function turn(ticks) {
    if (!firmware || !ticks) return;
    firmware._lr_emulator_turn(ticks);
    rotation = (rotation + ticks * 15) % 360;
    bezel.style.setProperty("--rotation", rotation + "deg");
}

function switchKnob(down) {
    if (press.disabled || press.classList.contains("active") === down) return;
    buttonEdges.push(down);
    press.classList.toggle("active", down);
}

function sampleTouch(event, down, edge = false) {
    const bounds = screen.getBoundingClientRect();
    const x = Math.floor((event.clientX - bounds.left) / bounds.width * screen.width);
    const y = Math.floor((event.clientY - bounds.top) / bounds.height * screen.height);
    const inside = (x - 240) ** 2 + (y - 240) ** 2 <= 240 ** 2;
    const sample = { x, y, down: down && inside, edge };
    const tail = touchSamples.at(-1);
    if (tail && !tail.edge && !edge && tail.down === sample.down) touchSamples[touchSamples.length - 1] = sample;
    else touchSamples.push(sample);
}

screen.addEventListener("pointerdown", event => {
    if (!firmware || event.button !== 0 || touchPointer !== null) return;
    touchPointer = event.pointerId;
    screen.setPointerCapture(touchPointer);
    screen.focus({ preventScroll: true });
    sampleTouch(event, true, true);
});
screen.addEventListener("pointermove", event => {
    if (event.pointerId === touchPointer) sampleTouch(event, true);
});
for (const type of ["pointerup", "pointercancel", "lostpointercapture"]) {
    screen.addEventListener(type, event => {
        if (event.pointerId !== touchPointer) return;
        sampleTouch(event, false, true);
        touchPointer = null;
    });
}

function bezelAngle(event) {
    const { left, top, width, height } = bezel.getBoundingClientRect();
    return Math.atan2(event.clientY - top - height / 2, event.clientX - left - width / 2);
}
bezel.addEventListener("pointerdown", event => {
    if (!firmware || event.target !== bezel || event.button !== 0 || knobPointer !== null) return;
    knobPointer = event.pointerId;
    bezel.setPointerCapture(knobPointer);
    angle = bezelAngle(event);
    angleRemainder = 0;
});
bezel.addEventListener("pointermove", event => {
    if (event.pointerId !== knobPointer) return;
    const next = bezelAngle(event);
    angleRemainder += Math.atan2(Math.sin(next - angle), Math.cos(next - angle));
    angle = next;
    const ticks = Math.trunc(angleRemainder / (Math.PI / 12));
    angleRemainder -= ticks * Math.PI / 12;
    turn(ticks);
});
bezel.addEventListener("lostpointercapture", event => {
    if (event.pointerId === knobPointer) knobPointer = null;
});
bezel.addEventListener("wheel", event => {
    if (!firmware || !event.deltaY || event.ctrlKey) return;
    event.preventDefault();
    turn(-Math.sign(event.deltaY));
}, { passive: false });

document.querySelector("#left").addEventListener("click", () => turn(-1));
document.querySelector("#right").addEventListener("click", () => turn(1));
press.addEventListener("pointerdown", event => {
    if (event.button !== 0) return;
    press.setPointerCapture(event.pointerId);
    switchKnob(true);
});
for (const type of ["pointerup", "pointercancel", "lostpointercapture"]) {
    press.addEventListener(type, () => switchKnob(false));
}
press.addEventListener("click", event => {
    if (event.detail === 0 && !press.classList.contains("active")) {
        switchKnob(true);
        switchKnob(false);
    }
});

const turnKeys = { ArrowLeft: -1, ArrowDown: -1, ArrowRight: 1, ArrowUp: 1 };
document.addEventListener("keydown", event => {
    if (event.altKey || event.ctrlKey || event.metaKey ||
        (event.target !== press && event.target.closest("button, select, input, a, pre"))) return;
    if (event.key in turnKeys) {
        event.preventDefault();
        turn(turnKeys[event.key]);
    } else if (event.key === "Enter" || event.key === " ") {
        event.preventDefault();
        switchKnob(true);
    }
});
document.addEventListener("keyup", event => {
    if (event.key === "Enter" || event.key === " ") switchKnob(false);
});
window.addEventListener("blur", () => switchKnob(false));
reset.addEventListener("click", boot);
profile.addEventListener("change", boot);
touch.addEventListener("change", boot);
boot();
