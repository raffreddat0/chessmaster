const fs = require("node:fs");

function isValidDailyDate(date) {
  if (typeof date !== "string" || !/^\d{4}-\d{2}-\d{2}$/.test(date)) return false;
  const parsed = new Date(`${date}T00:00:00.000Z`);
  return Number.isFinite(parsed.getTime()) && parsed.toISOString().slice(0, 10) === date;
}

function isValidMonth(month) {
  return typeof month === "string" && /^\d{4}-(0[1-9]|1[0-2])$/.test(month);
}

function isValidPuzzleId(puzzleId) {
  return typeof puzzleId === "string" && /^[A-Za-z0-9_-]{1,32}$/.test(puzzleId);
}

function createDailyPuzzleStore(filePath) {
  let puzzles = [];

  try {
    const data = JSON.parse(fs.readFileSync(filePath, "utf8"));
    if (Array.isArray(data)) {
      puzzles = data.filter((entry) =>
        entry && isValidDailyDate(entry.date) && isValidPuzzleId(entry.puzzleId)
      );
    }
  } catch (error) {
    if (error.code !== "ENOENT")
      console.error("Could not read saved daily puzzle database:", error);
  }

  function write() {
    const temporaryPath = `${filePath}.tmp`;
    fs.writeFileSync(temporaryPath, JSON.stringify(puzzles, null, 2));
    fs.renameSync(temporaryPath, filePath);
  }

  return {
    has(date) {
      return puzzles.some((entry) => entry.date === date);
    },
    list(month) {
      return puzzles
        .filter((entry) => entry.date.startsWith(`${month}-`))
        .sort((a, b) => a.date.localeCompare(b.date))
        .map((entry) => ({ ...entry }));
    },
    save(date, puzzleId) {
      if (!isValidDailyDate(date) || !isValidPuzzleId(puzzleId))
        throw new TypeError("Invalid daily puzzle date or ID.");

      const existing = puzzles.find((entry) => entry.date === date);
      if (existing?.puzzleId === puzzleId) return false;

      puzzles = puzzles.filter((entry) => entry.date !== date);
      puzzles.push({ date, puzzleId });
      write();
      return true;
    }
  };
}

module.exports = { createDailyPuzzleStore, isValidMonth };
