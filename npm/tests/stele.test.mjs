import test from "node:test";
import assert from "node:assert/strict";
import { nowMs, selfRssBytes, CapabilityRegistry, getSubstrate } from "../dist/index.js";

test("nowMs and selfRssBytes return valid positive metrics", () => {
  const t1 = nowMs();
  assert.ok(typeof t1 === "number" && t1 > 0, "nowMs must return a positive timestamp");

  const rss = selfRssBytes();
  assert.ok(typeof rss === "number" && rss > 0, "selfRssBytes must return positive memory usage");
});

test("CapabilityRegistry provides decoupled plug-and-play module registration", () => {
  const reg = new CapabilityRegistry();

  reg.register("temporal", { kind: "time-axis", version: 1 });
  reg.register("spatial", { kind: "space-axis", version: 1 });

  assert.equal(reg.has("temporal"), true);
  assert.equal(reg.has("spatial"), true);
  assert.equal(reg.has("vector"), false);

  const temporal = reg.get("temporal");
  assert.equal(temporal?.kind, "time-axis");

  assert.deepEqual(reg.list().sort(), ["spatial", "temporal"]);

  reg.unregister("temporal");
  assert.equal(reg.has("temporal"), false);
  assert.equal(reg.get("temporal"), null);
});

test("WasmSubstrate provides single-memory allocation and dynamic module registration", () => {
  const subA = getSubstrate();
  assert.ok(subA.memory instanceof WebAssembly.Memory);

  const ptr1 = subA.malloc(32);
  const ptr2 = subA.malloc(64);
  assert.ok(ptr1 > 0);
  assert.ok(ptr2 >= ptr1 + 32);

  // Dynamic module registration on the substrate
  subA.registerModule("custom_plugin", { run: () => 42 });
  assert.equal(subA.hasModule("custom_plugin"), true);
  assert.equal(subA.getModule("custom_plugin")?.run(), 42);

  // Singleton caching: second getSubstrate call returns exact same instance
  const subB = getSubstrate();
  assert.equal(subA, subB);

  // Kernel C ABI operations
  assert.equal(subA.kernelBoot(), 0);
  assert.equal(subA.kernelVersion(), 2);
  assert.equal(subA.kernelMount(0, "nonexistent_module", "{}"), -2);
  assert.equal(subA.kernelMountBin(0, "nonexistent_module", new Uint8Array([1, 2, 3, 4])), -2);
  assert.equal(subA.kernelAction(0, 1, "test"), -1);
  assert.equal(subA.kernelUnmount(0), 0);

  // In-WASM event bus ABI operations
  assert.equal(subA.eventEmit("test:event", { ok: true }), 0);
  assert.equal(subA.onEvent("test:event", "payload"), 0);
});

import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { spawn } from "node:child_process";
import { hasNativeFileLock, tryLockFile, unlockFile, isFileLocked } from "../dist/index.js";

test("native file lock: mutual exclusion, fixed inode, fail-closed, and instant SIGKILL release", async () => {
  assert.equal(hasNativeFileLock(), true, "stele_node.node native file lock must load");

  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "stele-lock-napi-"));
  const lockPath = path.join(dir, ".mm.lock");

  try {
    assert.equal(isFileLocked(lockPath), false);
    assert.equal(fs.existsSync(lockPath), false, "isFileLocked must not create file");

    const h1 = tryLockFile(lockPath);
    assert.ok(h1, "first tryLockFile must succeed");
    const ino1 = fs.statSync(lockPath).ino;
    assert.equal(isFileLocked(lockPath), true);
    assert.equal(tryLockFile(lockPath), null, "second tryLockFile while held must return null");

    unlockFile(h1);
    unlockFile(h1); // idempotent
    assert.equal(isFileLocked(lockPath), false);
    assert.equal(fs.statSync(lockPath).ino, ino1, "inode must remain fixed across release");

    // Cross-process exclusion + instant SIGKILL recovery
    const childScript = `
      import { tryLockFile } from ${JSON.stringify(new URL("../dist/index.js", import.meta.url).href)};
      const h = tryLockFile(${JSON.stringify(lockPath)});
      if (!h) process.exit(2);
      process.stdout.write("LOCKED\\n");
      setInterval(() => {}, 10000);
    `;
    const child = spawn(process.execPath, ["--input-type=module", "-e", childScript], {
      stdio: ["ignore", "pipe", "pipe"],
    });
    await new Promise((resolve, reject) => {
      child.stdout.on("data", (d) => {
        if (d.toString().includes("LOCKED")) resolve();
      });
      child.on("exit", (c) => reject(new Error(`child exited early: ${c}`)));
    });

    assert.equal(isFileLocked(lockPath), true);
    assert.equal(tryLockFile(lockPath), null);

    child.kill("SIGKILL");
    await new Promise((resolve) => child.on("exit", resolve));

    const h2 = tryLockFile(lockPath);
    assert.ok(h2, "lock must be immediately acquirable after holder SIGKILL");
    assert.equal(fs.statSync(lockPath).ino, ino1);
    unlockFile(h2);

    // Fatal OS error throws (fail closed)
    assert.throws(() => tryLockFile(path.join(dir, "missing_subdir", ".mm.lock")));
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
});
