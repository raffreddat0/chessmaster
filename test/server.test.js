const { test, before, after } = require("node:test");
const assert = require("node:assert/strict");
const { spawn } = require("node:child_process");
const path = require("node:path");
const WebSocket = require("ws");

const root = path.join(__dirname, "..");
const port = Number(process.env.PORT) || 1707;
let server;
let serverLog = "";

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

function connect(pathname) {
  return new Promise((resolve, reject) => {
    const ws = new WebSocket(`ws://127.0.0.1:${port}${pathname}`);
    const messages = [];
    ws.on("message", (data) => messages.push(data.toString()));
    ws.on("open", () => resolve({ ws, messages }));
    ws.on("error", reject);
    setTimeout(() => reject(new Error(`connect timeout ${pathname}`)), 5000);
  });
}

async function waitFor(fn, label, timeoutMs = 20000) {
  const start = Date.now();
  while (Date.now() - start < timeoutMs) {
    const value = fn();
    if (value) return value;
    await sleep(50);
  }
  throw new Error(`timeout waiting for ${label}\nserver log:\n${serverLog}`);
}

async function createGame() {
  const host = await connect("/?code=ONLINE");
  const codeMessage = await waitFor(
    () => host.messages.find((message) => message.startsWith("code ")),
    "host game code"
  );
  return { host, code: codeMessage.split(" ")[1] };
}

before(async () => {
  server = spawn(
    process.execPath,
    ["--require", path.join(__dirname, "fail-stockfish.cjs"), "index.js"],
    {
      cwd: root,
      env: { ...process.env, NODE_ENV: "test", PORT: String(port), auth: "test-secret" },
      stdio: ["ignore", "pipe", "pipe"]
    }
  );
  server.stdout.on("data", (data) => { serverLog += data; });
  server.stderr.on("data", (data) => { serverLog += data; });
  await sleep(800);
});

after(() => {
  server.kill("SIGTERM");
});

test("second player can join with a lowercase code, third player is rejected", async () => {
  const { host, code } = await createGame();

  const joiner = await connect(`/?code=${code.toLowerCase()}`);
  await waitFor(() => joiner.messages.includes("start"), "joiner start");
  await waitFor(() => host.messages.includes("joined"), "host joined");

  const third = await connect(`/?code=${code}`);
  await waitFor(() => third.messages.includes("error"), "third player error");
  assert.equal(third.messages.includes("start"), false);

  host.ws.close();
  joiner.ws.close();
  third.ws.close();
});

test("daily puzzle archive rejects invalid month values", async () => {
  const response = await fetch(`http://127.0.0.1:${port}/api/puzzles/daily/archive?month=2026-13`);
  assert.equal(response.status, 400);
  assert.deepEqual(await response.json(), { error: "month must use YYYY-MM format." });
});

test("daily puzzle archive returns saved records for the requested month", async () => {
  const response = await fetch(`http://127.0.0.1:${port}/api/puzzles/daily/archive?month=1900-01`);
  assert.equal(response.status, 200);
  assert.deepEqual(await response.json(), { month: "1900-01", puzzles: [] });
});

test("Stockfish API outage falls back to a legal move instead of looping", async () => {
  const { host } = await createGame();
  host.ws.send("level 15");
  await sleep(100);
  host.ws.send("e2e4");

  const blackMove = await waitFor(
    () => host.messages.find((message) => /^[a-h][1-8][a-h][1-8][qrbn]?$/.test(message)),
    "fallback black move"
  );
  assert.match(blackMove, /^[a-h][1-8][a-h][1-8][qrbn]?$/);
  assert.match(serverLog, /Stockfish API unavailable/);

  host.ws.close();
});

test("underpromotion is preserved in a human game", async () => {
  const { host, code } = await createGame();
  const joiner = await connect(`/?code=${code}`);
  await waitFor(() => joiner.messages.includes("start"), "joiner start");

  const moves = [
    [host, "e2e4"], [joiner, "d7d5"],
    [host, "e4d5"], [joiner, "c7c6"],
    [host, "d5c6"], [joiner, "g8f6"],
    [host, "c6b7"], [joiner, "b8d7"],
    [host, "b7a8n"]
  ];

  for (const [player, move] of moves) {
    const validBefore = player.messages.filter((m) => m.startsWith("valid")).length;
    player.ws.send(move);
    await waitFor(
      () => player.messages.filter((m) => m.startsWith("valid")).length > validBefore,
      `valid response for ${move}`
    );
  }

  // The opponent receives the underpromotion move unchanged.
  await waitFor(() => joiner.messages.includes("b7a8n"), "opponent underpromotion");

  host.ws.close();
  joiner.ws.close();
});
