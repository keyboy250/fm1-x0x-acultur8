import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { once } from 'node:events';

export function startBackend(python, bootstrapArgs, mode) {
  const child = spawn(python, [...bootstrapArgs, mode], { windowsHide: true, stdio: ['pipe', 'pipe', 'inherit'] });
  const stopped = once(child, 'close');
  const pending = new Map();
  const access = { inputs: new Map(), outputs: new Map() };
  let done = false, serial = 0, activeInput;

  const fail = error => {
    done = true;
    for (const item of pending.values()) {
      clearTimeout(item.timer);
      item.reject(error);
    }
    pending.clear();
  };
  child.on('error', fail);
  child.stdin.on('error', fail);
  child.on('close', () => fail(new Error('The WinMM worker closed')));
  createInterface({ input: child.stdout }).on('line', line => {
    let packet;
    try {
      packet = JSON.parse(line);
    } catch (error) {
      fail(error);
      return;
    }
    if (Array.isArray(packet.midi)) {
      activeInput?.onmidimessage?.({ data: packet.midi });
      return;
    }
    const item = pending.get(packet.id);
    if (!item) return;
    pending.delete(packet.id);
    clearTimeout(item.timer);
    if (packet.error) item.reject(new Error(packet.error));
    else item.resolve(packet.value);
  });

  function request(method, args, timeout = 4000) {
    if (done) return Promise.reject(new Error('WinMM worker is unavailable'));
    return new Promise((resolve, reject) => {
      const id = ++serial;
      const timer = setTimeout(() => {
        fail(new Error(`WinMM ${method} deadline expired; worker held`));
        child.stdin.end();
      }, timeout);
      pending.set(id, { resolve, reject, timer });
      child.stdin.write(JSON.stringify({ id, method, args }) + '\n');
    });
  }

  function port(direction, id) {
    return {
      state: 'connected', connection: 'closed',
      async open() {
        await request('open', [direction, id]);
        this.connection = 'open';
        if (direction === 'input') activeInput = this;
      },
      async close() {
        await request('close', [direction]);
        if (activeInput === this) activeInput = undefined;
        this.connection = 'closed';
      },
      async send(bytes) {
        if (direction !== 'output' || this.connection !== 'open') throw new Error('MIDI output is closed');
        await request('send', [Array.from(bytes)]);
      },
    };
  }

  return {
    access,
    async snapshot(phase, previousSequence) {
      const found = await request('snapshot', [phase, previousSequence ?? null], 40000);
      const [{ inputId, outputId }] = found.devices;
      access.inputs.clear();
      access.outputs.clear();
      access.inputs.set(inputId, port('input', inputId));
      access.outputs.set(outputId, port('output', outputId));
      return found;
    },
    async close() {
      child.stdin.end();
      let timer;
      try {
        const [status] = await Promise.race([
          stopped, new Promise((_, reject) => {
            timer = setTimeout(() => { child.kill(); reject(new Error('WinMM worker shutdown timed out')); }, 7000);
          }),
        ]);
        if (status !== 0) throw new Error(`WinMM worker exited with status ${status}`);
      } finally {
        clearTimeout(timer);
      }
    },
  };
}
