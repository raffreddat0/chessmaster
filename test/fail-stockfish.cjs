// Test fixture: simulate a Stockfish API outage for the server process.
const originalFetch = global.fetch;
global.fetch = async (url, options) => {
  if (String(url).includes("stockfish.online")) {
    throw new Error("simulated Stockfish API outage");
  }
  return originalFetch(url, options);
};
