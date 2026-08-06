/**
 * API handlers shared by the Vite dev middleware and the standalone production
 * server, so both behave identically.
 *
 * The only reason a server exists at all: the Have I Been Pwned v3 API needs an
 * API key and serves no CORS headers. A key shipped in client JavaScript would
 * be readable by anyone, so the lookup is proxied here and the key stays in the
 * environment.
 *
 * Set HIBP_API_KEY to enable it (https://haveibeenpwned.com/API/Key — a few
 * dollars a month). Without a key, /api/breaches returns 501 and the UI shows
 * the check as unconfigured rather than failing.
 *
 * Set HIBP_MOCK=1 to serve fixtures instead of calling out, which is how the
 * test suite exercises the whole path without a key or network access.
 */

const HIBP_BASE = "https://haveibeenpwned.com/api/v3";
const PWNED_BASE = "https://api.pwnedpasswords.com/range";
const USER_AGENT = "Veritrace-Exposure-Scanner";

/**
 * HIBP asks callers to rate-limit. A basic key allows one request per 1.5s, so
 * requests are serialised through this promise chain with a minimum gap, and
 * results are cached to avoid burning quota on repeat lookups.
 */
const MIN_GAP_MS = 1600;
let lastCallAt = 0;
let queue = Promise.resolve();

const cache = new Map();
const CACHE_TTL_MS = 10 * 60 * 1000;

function sleep(ms) {
  return new Promise((r) => setTimeout(r, ms));
}

function throttle(fn) {
  const run = queue.then(async () => {
    const wait = lastCallAt + MIN_GAP_MS - Date.now();
    if (wait > 0) await sleep(wait);
    lastCallAt = Date.now();
    return fn();
  });
  // Keep the chain alive even when a call rejects.
  queue = run.then(
    () => undefined,
    () => undefined,
  );
  return run;
}

const MOCK_BREACHES = [
  {
    Name: "ExampleForum",
    Title: "Example Forum",
    Domain: "exampleforum.com",
    BreachDate: "2016-03-14",
    AddedDate: "2017-01-08T02:52:31Z",
    PwnCount: 8_412_991,
    Description:
      "In March 2016 the hobbyist site Example Forum suffered a breach exposing usernames, email addresses and salted password hashes. <a href=\"https://example.com\">Read more</a>.",
    DataClasses: ["Email addresses", "Passwords", "Usernames", "IP addresses"],
    IsVerified: true,
    IsSensitive: false,
    IsFabricated: false,
    IsRetired: false,
    LogoPath: "",
  },
  {
    Name: "ShopDemo",
    Title: "ShopDemo",
    Domain: "shopdemo.example",
    BreachDate: "2019-11-02",
    AddedDate: "2020-02-19T11:04:00Z",
    PwnCount: 21_004_556,
    Description:
      "In late 2019 the retailer ShopDemo exposed customer records including names, physical addresses, phone numbers and partial payment card data.",
    DataClasses: [
      "Email addresses", "Names", "Physical addresses", "Phone numbers",
      "Partial credit card data", "Purchases",
    ],
    IsVerified: true,
    IsSensitive: false,
    IsFabricated: false,
    IsRetired: false,
    LogoPath: "",
  },
  {
    Name: "DataAggregatorLeak",
    Title: "Data Aggregator Leak",
    Domain: "",
    BreachDate: "2021-06-30",
    AddedDate: "2021-08-11T09:15:00Z",
    PwnCount: 106_000_000,
    Description:
      "A misconfigured storage bucket belonging to a marketing data aggregator exposed compiled consumer profiles. The data was never sold; it was simply left open.",
    DataClasses: [
      "Email addresses", "Names", "Physical addresses", "Phone numbers",
      "Date of birth", "Employers", "Job titles", "Genders",
    ],
    IsVerified: true,
    IsSensitive: false,
    IsFabricated: false,
    IsRetired: false,
    LogoPath: "",
  },
];

function json(res, status, body) {
  const payload = JSON.stringify(body);
  res.writeHead(status, {
    "Content-Type": "application/json; charset=utf-8",
    "Cache-Control": "no-store",
    "Content-Length": Buffer.byteLength(payload),
  });
  res.end(payload);
}

function isValidEmail(v) {
  return typeof v === "string" && /^[^\s@]+@[^\s@]+\.[^\s@]+$/.test(v) && v.length <= 254;
}

async function handleBreaches(url, res) {
  const email = url.searchParams.get("email");
  if (!isValidEmail(email)) {
    return json(res, 400, { error: "Provide a valid email address." });
  }

  const key = process.env.HIBP_API_KEY;
  const mock = process.env.HIBP_MOCK === "1";

  if (!key && !mock) {
    return json(res, 501, {
      error:
        "No HIBP API key configured. Set HIBP_API_KEY to enable breach lookups, " +
        "or use haveibeenpwned.com directly — its own search box is free.",
    });
  }

  if (mock) {
    // Deterministic by address so the UI can be exercised repeatedly, and so a
    // "clean" address is reachable for testing the no-breach path.
    const clean = email.toLowerCase().startsWith("clean@");
    return json(res, 200, { email, breaches: clean ? [] : MOCK_BREACHES });
  }

  const cached = cache.get(email);
  if (cached && Date.now() - cached.at < CACHE_TTL_MS) {
    return json(res, 200, { email, breaches: cached.breaches, cached: true });
  }

  try {
    const upstream = await throttle(() =>
      fetch(
        `${HIBP_BASE}/breachedaccount/${encodeURIComponent(email)}?truncateResponse=false`,
        { headers: { "hibp-api-key": key, "user-agent": USER_AGENT } },
      ),
    );

    // 404 is HIBP's "this address appears in no breach" answer, not an error.
    if (upstream.status === 404) {
      cache.set(email, { at: Date.now(), breaches: [] });
      return json(res, 200, { email, breaches: [] });
    }
    if (upstream.status === 401) {
      return json(res, 502, { error: "HIBP rejected the API key. Check HIBP_API_KEY." });
    }
    if (upstream.status === 429) {
      const retry = upstream.headers.get("retry-after") ?? "a few";
      return json(res, 429, { error: `Rate limited by HIBP. Try again in ${retry} seconds.` });
    }
    if (!upstream.ok) {
      return json(res, 502, { error: `HIBP returned HTTP ${upstream.status}.` });
    }

    const breaches = await upstream.json();
    cache.set(email, { at: Date.now(), breaches });
    return json(res, 200, { email, breaches });
  } catch (err) {
    return json(res, 502, { error: `Could not reach HIBP: ${err.message}` });
  }
}

/**
 * Optional passthrough for the Pwned Passwords range API. The browser normally
 * calls that endpoint directly — it is CORS-enabled and needs no key — but a
 * restrictive network or extension can block it, so this gives the client a
 * same-origin fallback. Only a five-character hash prefix passes through here;
 * no password and no full hash.
 */
/**
 * Deterministic stand-in for the range API, enabled with PWNED_MOCK=1. Contains
 * the real SHA-1 suffix of the literal string "password" so the "compromised"
 * path can be exercised, and returns plausible filler for every other prefix so
 * the "not found" path works too.
 */
const KNOWN_WEAK = {
  // SHA-1("password") = 5BAA61E4C9B93F3F0682250B6CF8331B7EE68FD8
  "5BAA6": ["1E4C9B93F3F0682250B6CF8331B7EE68FD8:10382543"],
};

function mockRange(prefix) {
  const lines = [...(KNOWN_WEAK[prefix] ?? [])];
  // Filler suffixes, derived from the prefix so the response is stable.
  let seed = parseInt(prefix, 16) || 1;
  for (let i = 0; i < 400; i++) {
    seed = (seed * 1103515245 + 12345) & 0x7fffffff;
    const suffix = seed.toString(16).toUpperCase().padStart(35, "A").slice(0, 35);
    lines.push(`${suffix}:${(seed % 900) + 1}`);
  }
  return lines.join("\r\n");
}

async function handlePwnedRange(prefix, res) {
  if (!/^[0-9A-Fa-f]{5}$/.test(prefix)) {
    return json(res, 400, { error: "Prefix must be exactly 5 hex characters." });
  }
  if (process.env.PWNED_MOCK === "1") {
    res.writeHead(200, { "Content-Type": "text/plain; charset=utf-8", "Cache-Control": "no-store" });
    res.end(mockRange(prefix.toUpperCase()));
    return;
  }
  try {
    const upstream = await fetch(`${PWNED_BASE}/${prefix.toUpperCase()}`, {
      headers: { "user-agent": USER_AGENT, "add-padding": "true" },
    });
    if (!upstream.ok) {
      return json(res, 502, { error: `Pwned Passwords returned HTTP ${upstream.status}.` });
    }
    const body = await upstream.text();
    res.writeHead(200, {
      "Content-Type": "text/plain; charset=utf-8",
      "Cache-Control": "no-store",
    });
    res.end(body);
  } catch (err) {
    return json(res, 502, { error: `Could not reach Pwned Passwords: ${err.message}` });
  }
}

/**
 * Routes /api/* requests. Returns true when handled, false to let the caller
 * fall through to static file serving.
 */
export async function handleApi(req, res) {
  const url = new URL(req.url, "http://localhost");
  if (!url.pathname.startsWith("/api/")) return false;

  if (req.method !== "GET") {
    json(res, 405, { error: "Only GET is supported." });
    return true;
  }

  if (url.pathname === "/api/config") {
    json(res, 200, {
      hibpConfigured: Boolean(process.env.HIBP_API_KEY) || process.env.HIBP_MOCK === "1",
      hibpMock: process.env.HIBP_MOCK === "1",
    });
    return true;
  }

  if (url.pathname === "/api/breaches") {
    await handleBreaches(url, res);
    return true;
  }

  const range = url.pathname.match(/^\/api\/pwned-range\/([^/]+)$/);
  if (range) {
    await handlePwnedRange(range[1], res);
    return true;
  }

  json(res, 404, { error: "Unknown endpoint." });
  return true;
}
