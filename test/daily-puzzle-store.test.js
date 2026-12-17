const { test } = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const os = require("node:os");
const path = require("node:path");
const { createDailyPuzzleStore, isValidMonth } = require("../daily-puzzle-store");

function createTemporaryStore(t) {
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), "chessmaster-daily-puzzles-"));
  t.after(() => fs.rmSync(directory, { recursive: true, force: true }));
  return path.join(directory, "daily-puzzles.json");
}

test("daily puzzle IDs are upserted by date and persist across store instances", (t) => {
  const filePath = createTemporaryStore(t);
  const store = createDailyPuzzleStore(filePath);

  assert.equal(store.save("2026-12-02", "puzzle02"), true);
  assert.equal(store.save("2026-12-01", "puzzle01"), true);
  assert.equal(store.save("2026-12-02", "puzzle02"), false);
  assert.equal(store.save("2026-12-02", "updated02"), true);

  assert.deepEqual(store.list("2026-12"), [
    { date: "2026-12-01", puzzleId: "puzzle01" },
    { date: "2026-12-02", puzzleId: "updated02" }
  ]);
  assert.deepEqual(createDailyPuzzleStore(filePath).list("2026-12"), store.list("2026-12"));
  assert.deepEqual(store.list("2026-11"), []);
});

test("daily puzzle storage rejects invalid dates, IDs, and archive months", (t) => {
  const store = createDailyPuzzleStore(createTemporaryStore(t));

  assert.throws(() => store.save("2026-02-30", "puzzle01"), TypeError);
  assert.throws(() => store.save("2026-12-01", "../puzzle"), TypeError);
  assert.equal(isValidMonth("2026-12"), true);
  assert.equal(isValidMonth("2026-13"), false);
  assert.equal(isValidMonth("2026-1"), false);
});
