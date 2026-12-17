const express = require("express");
const path = require("path");
const http = require("http");
const fs = require("fs");
const { Server } = require("ws");
const Chess = require("chess.js").Chess;
const openings = require("./openings.json");
const { createDailyPuzzleStore, isValidMonth } = require("./daily");
require("dotenv").config();

const app = express();
const port = Number(process.env.PORT) || 1707;
const gameDatabasePath = path.join(__dirname, "games.json");
const dailyPuzzleDatabasePath = path.join(__dirname, "daily.json");
const gameRetentionMs = 7 * 24 * 60 * 60 * 1000;
const dailyPuzzleStore = createDailyPuzzleStore(dailyPuzzleDatabasePath);

function getUtcDateKey(date = new Date()) {
  return date.toISOString().slice(0, 10);
}

function getUtcMonthKey(date = new Date()) {
  return getUtcDateKey(date).slice(0, 7);
}

let dailyPuzzleSyncPromise = null;

async function syncDailyPuzzleForToday() {
  const now = new Date();
  if (now.getUTCHours() < 1) return;
  const date = getUtcDateKey(now);
  if (dailyPuzzleStore.has(date)) return;
  if (dailyPuzzleSyncPromise) return dailyPuzzleSyncPromise;

  dailyPuzzleSyncPromise = (async () => {
    try {
      const response = await fetch("https://lichess.org/api/puzzle/daily", {
        headers: {
          Accept: "application/json",
          "User-Agent": "Chess Master (https://github.com/raffreddat0/chessmaster)"
        },
        signal: AbortSignal.timeout(5000)
      });
      if (!response.ok)
        throw new Error(`Lichess returned HTTP ${response.status}.`);

      const data = await response.json();
      if (getUtcDateKey() !== date) return;
      dailyPuzzleStore.save(date, data?.puzzle?.id);
    } catch (error) {
      console.warn("Could not archive today's Lichess puzzle:", error);
    } finally {
      dailyPuzzleSyncPromise = null;
    }
  })();

  return dailyPuzzleSyncPromise;
}

function scheduleDailyPuzzleSync() {
  const now = new Date();
  const nextSync = new Date(Date.UTC(
    now.getUTCFullYear(),
    now.getUTCMonth(),
    now.getUTCDate(),
    1
  ));
  if (nextSync <= now) nextSync.setUTCDate(nextSync.getUTCDate() + 1);
  const timer = setTimeout(async () => {
    await syncDailyPuzzleForToday();
    scheduleDailyPuzzleSync();
  }, nextSync.getTime() - Date.now());
  timer.unref();
}

function writeGameDatabase() {
  const temporaryPath = `${gameDatabasePath}.tmp`;
  fs.writeFileSync(temporaryPath, JSON.stringify(completedGames, null, 2));
  fs.renameSync(temporaryPath, gameDatabasePath);
}

function pruneCompletedGames(now = Date.now()) {
  const remainingGames = completedGames.filter((record) => {
    if (!record || typeof record.code !== "string" || !Array.isArray(record.moves))
      return false;
    if (!["white", "black", "draw"].includes(record.result))
      return false;
    const completedAt = Date.parse(record.date);
    return Number.isFinite(completedAt) && now - completedAt < gameRetentionMs;
  });

  if (remainingGames.length !== completedGames.length) {
    completedGames = remainingGames;
    writeGameDatabase();
  }
}

function loadGameDatabase() {
  fs.mkdirSync(path.dirname(gameDatabasePath), { recursive: true });

  try {
    const database = JSON.parse(fs.readFileSync(gameDatabasePath, "utf8"));
    return Array.isArray(database) ? database : [];
  } catch (error) {
    if (error.code !== "ENOENT")
      console.error("Could not read saved game database:", error);
    return [];
  }
}

let completedGames = loadGameDatabase();
pruneCompletedGames();
writeGameDatabase();

function saveCompletedGame(code, chess) {
  if (!code || !chess.isGameOver()) return;

  const normalizedCode = code.toUpperCase();
  pruneCompletedGames();
  if (completedGames.some((record) => record.code === normalizedCode)) return;

  const moves = chess.history({ verbose: true }).map((move) =>
    `${move.from}${move.to}${move.promotion || ""}`
  );
  const result = chess.isDraw()
    ? "draw"
    : (chess.turn() === "w" ? "black" : "white");

  completedGames.push({
    code: normalizedCode,
    moves,
    fen: chess.fen(),
    result,
    date: new Date().toISOString()
  });
  writeGameDatabase();
}

const gameCleanupInterval = setInterval(pruneCompletedGames, 24 * 60 * 60 * 1000);
gameCleanupInterval.unref();

app.use(express.static(path.join(__dirname, "public")));

// Serve the exact chess.js version used by the server to the browser,
// so client and server never run different chess rules/APIs.
app.get("/vendor/chess.js", (req, res) => {
  res.sendFile(path.join(__dirname, "node_modules/chess.js/dist/esm/chess.js"));
});

app.get("/api", (req, res) => {
  return res.json({ message: "Checkmate!" });
});

app.get("/api/puzzles/daily/archive", async (req, res) => {
  const month = typeof req.query.month === "string" ? req.query.month : getUtcMonthKey();
  if (!isValidMonth(month))
    return res.status(400).json({ error: "month must use YYYY-MM format." });

  if (month === getUtcMonthKey())
    await syncDailyPuzzleForToday();

  return res.json({ month, puzzles: dailyPuzzleStore.list(month) });
});

app.get("/api/games/:code", (req, res) => {
  const code = (req.params.code || "").toString().trim().toUpperCase();
  if (!code) return res.json({ exist: false });
  if (code === "ONLINE") return res.json({ exist: true });

  const exist = games.includes(code) || (sessions[code] && sessions[code].length === 2);
  return res.json({ exist });
});

app.get("/api/replays", (req, res) => {
  pruneCompletedGames();
  const games = [...completedGames]
    .sort((a, b) => Date.parse(b.date) - Date.parse(a.date))
    .map(({ code, result, date, moves }) => ({
      code,
      result,
      date,
      moves: moves.length
    }));
  return res.json(games);
});

app.get("/api/replays/:code", (req, res) => {
  pruneCompletedGames();
  const code = (req.params.code || "").trim().toUpperCase();
  const game = completedGames.find((record) => record.code === code);
  if (!game) return res.json({ exist: false });
  return res.json({ ...game, exist: true });
});

app.get("/credits", (req, res) => {
  res.sendFile(path.join(__dirname, "./credits.html"));
});

app.get("/about", (req, res) => {
  res.sendFile(path.join(__dirname, "./about.html"));
});

app.get("/docs", (req, res) => {
  const queryParam = (req.query.lang || Object.keys(req.query)[0] || "").toLowerCase();
  const isItalian = queryParam === "it" || queryParam === "ita";
  const fileName = isItalian ? "DocsITA.pdf" : "DocsENG.pdf";

  res.sendFile(path.join(__dirname, "docs", fileName));
});

app.get("/", (req, res) => {
  res.sendFile(path.join(__dirname, "./index.html"));
});

app.get("/index.html", (req, res) => {
  res.redirect("/");
});

app.get("/LOCAL", (req, res) => {
  res.sendFile(path.join(__dirname, "./local.html"));
});

app.get("/PUZZLE", (req, res) => {
  res.sendFile(path.join(__dirname, "./puzzle.html"));
});

app.get("/ONLINE", (req, res) => {
  res.sendFile(path.join(__dirname, "./game.html"));
});

app.use((req, res) => {
  if (!req.accepts("html")) {
    return res.sendStatus(404);
  }

  res.sendFile(path.join(__dirname, "./game.html"));
});

const server = http.createServer(app);
const wss = new Server({ server });

let games = [];
function generateCode() {
  const letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  const numbers = "0123456789";

  let codeArray = [];
  for (let i = 0; i < 3; i++) {
    const randomIndex = Math.floor(Math.random() * letters.length);
    codeArray.push(letters[randomIndex]);
  }

  for (let i = 0; i < 3; i++) {
    const randomIndex = Math.floor(Math.random() * numbers.length);
    codeArray.push(numbers[randomIndex]);
  }

  for (let i = codeArray.length - 1; i > 0; i--) {
    const j = Math.floor(Math.random() * (i + 1));
    [codeArray[i], codeArray[j]] = [codeArray[j], codeArray[i]];
  }

  const code = codeArray.join("");
  if (completedGames.some((record) => record.code === code) || games.includes(code))
    return generateCode();

  return code;
}

// Bot strength per level (1-15, labelled 400-2650 Elo in the UI).
// Depth and random-move ("mistake") chance both scale with level, and the
// top level plays no random moves, so the labels are closer to reality
// than a flat 5% random-move rate at every mid/high level.
const BOT_LEVELS = [
  { depth: 1, mistakeChance: 0.50 },
  { depth: 2, mistakeChance: 0.42 },
  { depth: 3, mistakeChance: 0.35 },
  { depth: 4, mistakeChance: 0.28 },
  { depth: 5, mistakeChance: 0.22 },
  { depth: 6, mistakeChance: 0.17 },
  { depth: 7, mistakeChance: 0.13 },
  { depth: 8, mistakeChance: 0.10 },
  { depth: 9, mistakeChance: 0.07 },
  { depth: 10, mistakeChance: 0.05 },
  { depth: 11, mistakeChance: 0.035 },
  { depth: 12, mistakeChance: 0.02 },
  { depth: 13, mistakeChance: 0.01 },
  { depth: 14, mistakeChance: 0.005 },
  { depth: 15, mistakeChance: 0 }
];

function botLevel(level) {
  const clamped = Math.max(1, Math.min(BOT_LEVELS.length, Number(level) || 1));
  return BOT_LEVELS[clamped - 1];
}

const getStockfishMove = async (fen, depth) => {
  const url = "https://stockfish.online/api/s/v2.php";
  const params = new URLSearchParams({
    fen: fen,
    depth: Math.max(Math.min(depth, 15), 1)
  });

  try {
    const response = await fetch(`${url}?${params}`, {
      signal: AbortSignal.timeout(5000)
    });
    if (!response.ok) return null;
    const data = await response.json();

    if (data.success && typeof data.continuation === "string") {
      const continuation = data.continuation.split(" ");
      if (!/^[a-h][1-8][a-h][1-8][qrbn]?$/.test(continuation[0] || ""))
        return null;
      return { bestmove: continuation[0], evaluation: data.evaluation, mate: data.mate };
    } else {
      throw new Error("Error in Stockfish response");
    }
  } catch (error) {
    return null;
  }
};

function truncateFen(fen) {
  if (!fen || typeof fen !== 'string') return '';
  const parts = fen.trim().split(/\s+/);

  if (parts.length >= 4)
    return parts.slice(0, 4).join(' ');

  return fen.trim();
}

function getWinChance(centipawn) {
  const cp = centipawn * 100;
  return 1 / (1 + Math.pow(10, -cp / 400));
}

async function analyze(game, dataBefore) {
  const fen = game.fen();

  const opening = openings[truncateFen(fen)];
  if (opening?.name) return opening.name;
  if (!dataBefore) return "";

  const dataAfter = await getStockfishMove(fen, 15);
  if (!dataAfter) return "";

  const history = game.history({ verbose: true });
  const move = history[history.length - 1];
  if (!move) return "";

  const playedMoveUCI = move.from + move.to + (move.promotion || '');

  // stockfish.online reports evaluation/mate from White's perspective,
  // regardless of who is to move. Normalize both to the mover's
  // perspective, otherwise Black's good moves look like blunders.
  const sign = move.color === "w" ? 1 : -1;
  const mateBefore = dataBefore.mate === null ? null : sign * dataBefore.mate;
  const mateAfter = dataAfter.mate === null ? null : sign * dataAfter.mate;

  if (playedMoveUCI === dataBefore.bestmove) {
    if (mateBefore !== null && mateBefore > 0 && mateBefore <= 5) {
      return "Brilliant (!!)";
    }
    return "Best Move";
  }

  if (mateBefore !== null || mateAfter !== null) {
    if (mateBefore !== null && mateBefore > 0 && (mateAfter === null || mateAfter <= 0)) {
      return "Miss (X)";
    }
    if (mateAfter !== null && mateAfter < 0 && !(mateBefore !== null && mateBefore < 0)) {
      return "Blunder (??)";
    }
    return "Excellent (!)";
  }

  if (dataBefore.evaluation === null || dataAfter.evaluation === null) return "";

  const winChanceBefore = getWinChance(sign * dataBefore.evaluation);
  const winChanceAfter = getWinChance(sign * dataAfter.evaluation);

  const winChanceLoss = Math.max(0, winChanceBefore - winChanceAfter);
  if (winChanceLoss <= 0.005) {
    return "Great (!!)";
  } else if (winChanceLoss <= 0.02) {
    return "Excellent (!)";
  } else if (winChanceLoss <= 0.06) {
    return "Good";
  } else if (winChanceLoss <= 0.12) {
    return "Inaccuracy (!?)";
  } else if (winChanceLoss <= 0.25) {
    return "Mistake (?)";
  } else {
    return "Blunder (??)";
  }
}

// Parse a UCI move message, preserving underpromotion (e7e8n etc.).
// Returns null for anything that is not a well-formed UCI move.
function parseMove(message) {
  if (!/^[a-h][1-8][a-h][1-8][qrbn]?$/.test(message)) return null;
  return {
    from: message.substring(0, 2),
    to: message.substring(2, 4),
    promotion: message[4] || "q"
  };
}

let sessions = {};
wss.on("connection", (ws, req) => {
  const urlParams = new URLSearchParams(req.url.split("?")[1]);
  let code = urlParams.get("code");
  let auth = urlParams.get("auth");

  if (code) code = code.trim().toUpperCase();

  if (!code && !auth) {
    ws.close();
    return;
  }

  // A joiner is only valid as the second player in a game that is still
  // waiting in the lobby. This rejects unknown codes, games that already
  // switched to Stockfish, and any third player trying to join a full game.
  if (code && code !== "ONLINE" &&
    (!games.includes(code) || !sessions[code] || sessions[code].length !== 1)) {
    ws.send("error");
    ws.close();
    return;
  }

  if (auth && process.env.auth !== auth) {
    ws.close();
    return;
  }

  if (code === "ONLINE") {
    code = null;
    auth = "online";
  }

  if (code) {
    sessions[code].push(ws);
    sessions[code][0].send("joined");
    ws.send("start");
  }

  console.log("Client connected");

  let pongTimeout;
  const heartbeat = () => {
    if (ws.readyState === ws.OPEN) {
      ws.ping();

      pongTimeout = setTimeout(() => {
        try {
          ws.terminate();
        } catch { }
      }, 5000);
    }
  };

  const heartbeatInterval = setInterval(heartbeat, 30000);

  ws.on("pong", (data) => {
    clearTimeout(pongTimeout);
  });

  let level = 1;
  let chess = new Chess();
  let timer = null;
  let wait = code ? true : false;
  let game = code;
  let analysis = null;

  if (auth === "online") {
    chess = new Chess();
    wait = false;
    game = generateCode();
    games.push(game);
    sessions[game] = [ws];

    console.log("New game created:", game);
    ws.send("code " + game);
  }

  if (!code)
    ws.on("message", async (data) => {
      const message = data.toString();

      if (message.startsWith("level")) {
        level = parseInt(message.split(" ")[1]) || 1;
        level = Math.max(level, 1);
        level = Math.min(level, 15);
        console.log(`Level set to ${level}`);
        return;
      }

      if (sessions[game]?.length === 2 && message === "history") {
        const moves = chess.history({ verbose: true }).map((m) => {
          const promo = m.promotion ? String(m.promotion) : "";
          return `${m.from}${m.to}${promo}`;
        });
        sessions[game][1].emit("message", "history " + JSON.stringify(moves));
        return;
      }

      if (message.startsWith("timer")) {
        const timestamp = message.replace("timer", "").trim();
        if (timer && !timestamp)
          sessions[game][1].emit("message", "timer " + timer);
        else if (timestamp)
          timer = Number(timestamp);
        return;
      }

      if (message === "start") {
        chess = new Chess();
        wait = false;
        analysis = null;
        if (!code) {
          game = generateCode();
          games.push(game);
          sessions[game] = [ws];
        }

        console.log("New game created:", game);
        ws.send("code " + game);
        return;
      }

      if (message === "exit") {
        console.log("Game terminated");
        analysis = null;
        wait = false;
        timer = null;
        if (sessions[game]?.length === 2)
          sessions[game][1].close();
        sessions[game] = [];
        games = games.filter(code => code !== game);
        game = null;
        return;
      }

      if (wait) {
        let piece;
        try {
          piece = chess.move(parseMove(message)).piece;
        } catch (error) {
          sessions[game]?.[1]?.emit("message", "invalid");
          return;
        }

        wait = false;
        ws.send(auth === "online" ? message : (piece + message));
        if (chess.isGameOver()) {
          saveCompletedGame(game, chess);
          ws.send(chess.isDraw() ? "draw" : "lose");
          return;
        }

        if (chess.isCheck())
          ws.send("check");

        analysis = await getStockfishMove(chess.fen(), 15);
        return;
      }

      console.log(`User: ${message}`);
      try {
        chess.move(parseMove(message));
      } catch (error) {
        ws.send("invalid");
        return;
      }

      if (!timer) {
        timer = Date.now() / 1000;
        ws.send("timer " + timer);
      }

      const result = await analyze(chess, analysis);
      ws.send("valid " + result);

      if (chess.isGameOver()) {
        saveCompletedGame(game, chess);
        ws.send(chess.isDraw() ? "draw" : "win");
      }

      if (sessions[game]?.length === 2) {
        sessions[game][1].emit("message", message);
        wait = true;
        return;
      }

      if ((chess.history().length > 1 && games.includes(game)) || chess.isGameOver())
        return;

      if (games.includes(game)) {
        ws.send("stockfish");
        games = games.filter(code => code !== game);
      }

      async function stockfish() {
        const legalMoves = chess.moves({ verbose: true });
        if (legalMoves.length === 0) return;

        const randomLegalMove = () =>
          legalMoves[Math.floor(Math.random() * legalMoves.length)];
        const mistakeChance = botLevel(level).mistakeChance;

        let chosen = null;
        if (Math.random() < mistakeChance) {
          chosen = randomLegalMove();
          await new Promise(r => setTimeout(r, 500));
        } else {
          // Bounded retries: if the Stockfish API is down or returns an
          // invalid move, fall back to a random legal move instead of
          // retrying forever and leaving the game stuck.
          for (let attempt = 1; attempt <= 3 && !chosen; attempt++) {
            const stockfishMove = await getStockfishMove(chess.fen(), botLevel(level).depth);
            if (stockfishMove?.bestmove) {
              const candidate = {
                from: stockfishMove.bestmove.substring(0, 2),
                to: stockfishMove.bestmove.substring(2, 4),
                promotion: stockfishMove.bestmove[4] || "q"
              };
              if (legalMoves.some((move) =>
                move.from === candidate.from &&
                move.to === candidate.to &&
                (!move.promotion || move.promotion === candidate.promotion))) {
                chosen = candidate;
                break;
              }
            }
            if (attempt < 3)
              await new Promise(r => setTimeout(r, 2000));
          }
          if (!chosen) {
            console.error("Stockfish API unavailable, playing a random legal move");
            chosen = randomLegalMove();
          }
        }

        const result = chess.move(chosen);
        if (!result) return;

        const uci = `${result.from}${result.to}${result.promotion || ""}`;
        const piece = result.piece;

        console.log(`Stockfish: ${uci}`);
        if (ws.readyState === ws.OPEN)
          ws.send(auth === "online" ? uci : (piece + uci));
      }

      await new Promise(r => setTimeout(r, auth === "online" ? 1500 : 3000));
      await stockfish();
      if (chess.isGameOver()) {
        saveCompletedGame(game, chess);
        ws.send(chess.isDraw() ? "draw" : "lose");
        return;
      }

      if (chess.isCheck())
        ws.send("check");

      analysis = await getStockfishMove(chess.fen(), 15);
    });
  else {
    ws.on("message", async (data) => {
      const message = data.toString();

      if (message.startsWith("history")) {
        try {
          const payload = JSON.parse(message.replace("history ", ""));
          if (Array.isArray(payload)) {
            chess = new Chess();
            for (const m of payload) {
              if (typeof m !== "string") continue;
              const from = m.slice(0, 2);
              const to = m.slice(2, 4);
              const promotion = m.length > 4 ? m.slice(4, 5) : "q";
              chess.move({ from, to, promotion });
            }
          } else if (typeof payload === "string") {
            chess.load(payload);
          }
        } catch { }
        wait = chess.turn() === "w";
        ws.send(message);
        return;
      }

      if (message.startsWith("timer")) {
        if (timer) return;
        const payload = message.replace("timer", "").trim();
        if (payload)
          timer = Number(payload);
        else
          timer = Date.now() / 1000;
        ws.send("timer " + timer);
        return;
      }

      if (wait) {
        try {
          chess.move(parseMove(message));
        } catch (error) {
          console.log(error.description);
          sessions[game]?.[0]?.emit("message", "invalid");
          return;
        }

        wait = false;
        ws.send(message);

        if (chess.isGameOver()) {
          saveCompletedGame(game, chess);
          ws.send(chess.isDraw() ? "draw" : "lose");
          return;
        }

        analysis = await getStockfishMove(chess.fen(), 15);
        return;
      }

      console.log(`Opponent: ${message}`);
      try {
        chess.move(parseMove(message));
      } catch (error) {
        console.log(error.description);
        ws.send("invalid");
        return;
      }

      const result = await analyze(chess, analysis);
      ws.send("valid " + result);

      if (chess.isGameOver()) {
        saveCompletedGame(game, chess);
        ws.send(chess.isDraw() ? "draw" : "win");
      }

      if (sessions[game]?.length === 2) {
        sessions[game][0].emit("message", message);
        wait = true;
        return;
      }

    });
    sessions[game][0].emit("message", "history");
    sessions[game][0].emit("message", "timer");
  }

  ws.on("close", () => {
    console.log("Client disconnesso");
    if (!code) {
      if (sessions[game]?.length === 2)
        sessions[game][1].close();
      sessions[game] = [];
      games = games.filter(code => code !== game);
      game = null;
      timer = null;
    } else
      sessions[game] = sessions[game]?.slice(0, 1) || [];
    clearInterval(heartbeatInterval);
    clearTimeout(pongTimeout);
  });
});

server.listen(port, "0.0.0.0", () => {
  console.log(`Server listening on port http://localhost:${port}`);
});

if (process.env.NODE_ENV !== "test") {
  void syncDailyPuzzleForToday();
  scheduleDailyPuzzleSync();
}

process.on("uncaughtException", (error) => {
  console.error(error);
});

process.on("unhandledRejection", (reason) => {
  console.error(reason);
});
