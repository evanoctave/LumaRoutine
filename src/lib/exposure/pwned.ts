/**
 * Pwned Passwords lookup using the range API's k-anonymity model.
 *
 * The password itself never leaves this machine. We SHA-1 it locally, send the
 * first five hex characters of the hash, and get back every known suffix
 * sharing that prefix — typically 400-900 of them. The comparison against our
 * own suffix happens here, in the browser, so the service cannot tell which
 * candidate was ours, and never sees the password or its full hash.
 *
 * No API key is needed for this endpoint.
 */

const DEFAULT_BASE = "https://api.pwnedpasswords.com/range";

async function sha1Hex(input: string): Promise<string> {
  if (!globalThis.crypto?.subtle) {
    throw new Error(
      "Web Crypto is unavailable. This needs a secure context — https, or localhost.",
    );
  }
  const bytes = new TextEncoder().encode(input);
  const digest = await globalThis.crypto.subtle.digest("SHA-1", bytes);
  return Array.from(new Uint8Array(digest))
    .map((b) => b.toString(16).padStart(2, "0"))
    .join("")
    .toUpperCase();
}

export interface PwnedResult {
  /** How many times the password appears across known breach corpora. */
  count: number;
  /** The five characters actually transmitted, so the UI can show them. */
  prefixSent: string;
  /** How many candidate hashes came back — the size of the crowd we hid in. */
  suffixesChecked: number;
}

/** Same-origin proxy, used when the direct call can't be made. */
const FALLBACK_BASE = "/api/pwned-range";

/**
 * Fetches the hash range, preferring a direct call to the service. Corporate
 * networks, DNS filters and privacy extensions all block that host, so a
 * network-level failure falls back to this app's own passthrough. Only the
 * prefix travels either way.
 */
async function fetchRange(prefix: string, baseUrl: string): Promise<string> {
  try {
    const res = await fetch(`${baseUrl}/${prefix}`, { headers: { "Add-Padding": "true" } });
    if (!res.ok) throw new Error(`Pwned Passwords returned HTTP ${res.status}`);
    return await res.text();
  } catch (direct) {
    if (baseUrl === FALLBACK_BASE) throw direct;
    const res = await fetch(`${FALLBACK_BASE}/${prefix}`);
    if (!res.ok) {
      throw new Error(
        `Could not reach Pwned Passwords directly or via this app's proxy (HTTP ${res.status}).`,
      );
    }
    return await res.text();
  }
}

export async function checkPassword(
  password: string,
  baseUrl: string = DEFAULT_BASE,
): Promise<PwnedResult> {
  const hash = await sha1Hex(password);
  const prefix = hash.slice(0, 5);
  const suffix = hash.slice(5);

  const body = await fetchRange(prefix, baseUrl);

  let count = 0;
  let suffixesChecked = 0;
  for (const line of body.split("\n")) {
    const trimmed = line.trim();
    if (!trimmed) continue;
    suffixesChecked++;
    const [candidate, times] = trimmed.split(":");
    if (candidate === suffix) {
      // Padded entries are returned with a count of 0 and must be ignored.
      const parsed = parseInt(times ?? "0", 10);
      count = Number.isNaN(parsed) ? 0 : parsed;
    }
  }

  return { count, prefixSent: prefix, suffixesChecked };
}

/** Plain-language read on a hit count. */
export function passwordVerdict(count: number): { title: string; body: string; level: "bad" | "warn" | "ok" } {
  if (count === 0) {
    return {
      level: "ok",
      title: "Not in any known breach corpus",
      body:
        "This password does not appear in the ~850 million compromised passwords Pwned Passwords tracks. That is not proof it is strong — a short password nobody has leaked yet is still guessable — but it is not on the lists attackers load first.",
    };
  }
  if (count < 100) {
    return {
      level: "warn",
      title: `Seen ${count.toLocaleString()} times`,
      body:
        "This has appeared in breach data. Any password on these lists is in the dictionaries used for credential-stuffing attacks, regardless of how rare it looks. Change it anywhere you use it.",
    };
  }
  return {
    level: "bad",
    title: `Seen ${count.toLocaleString()} times`,
    body:
      "This is a well-known compromised password and will be among the first tried against any account. Change it everywhere it is used, and do not use a variation of it.",
  };
}
