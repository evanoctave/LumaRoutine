import type { Breach } from "./types";

/**
 * Breach lookup for an email address, via this app's own /api/breaches proxy.
 *
 * The lookup cannot be done from the browser directly: the HIBP v3 API requires
 * an API key, sends no CORS headers, and a key shipped to the client would be
 * public. So the request goes to our small local server, which holds the key in
 * an environment variable and forwards it.
 */

export interface BreachResponse {
  email: string;
  breaches: Breach[];
}

export class UnconfiguredError extends Error {}

interface RawBreach {
  Name?: string;
  Title?: string;
  Domain?: string;
  BreachDate?: string;
  AddedDate?: string;
  PwnCount?: number;
  Description?: string;
  DataClasses?: string[];
  IsVerified?: boolean;
  IsSensitive?: boolean;
  IsFabricated?: boolean;
  IsRetired?: boolean;
  LogoPath?: string;
}

function normalizeBreach(raw: RawBreach): Breach {
  return {
    name: raw.Name ?? "",
    title: raw.Title ?? raw.Name ?? "Unknown service",
    domain: raw.Domain ?? "",
    breachDate: raw.BreachDate ?? "",
    addedDate: raw.AddedDate ?? "",
    pwnCount: raw.PwnCount ?? 0,
    // HIBP descriptions contain HTML links; we render as text, so strip tags.
    description: (raw.Description ?? "").replace(/<[^>]*>/g, ""),
    dataClasses: raw.DataClasses ?? [],
    isVerified: raw.IsVerified ?? false,
    isSensitive: raw.IsSensitive ?? false,
    isFabricated: raw.IsFabricated ?? false,
    isRetired: raw.IsRetired ?? false,
    logoPath: raw.LogoPath ?? "",
  };
}

export async function lookupBreaches(
  email: string,
  baseUrl = "/api/breaches",
): Promise<BreachResponse> {
  const res = await fetch(`${baseUrl}?email=${encodeURIComponent(email)}`);

  if (res.status === 501) {
    const body = await res.json().catch(() => ({ error: "" }));
    throw new UnconfiguredError(
      body.error || "No HIBP API key is configured on the server.",
    );
  }
  if (!res.ok) {
    const body = await res.json().catch(() => ({ error: "" }));
    throw new Error(body.error || `Lookup failed with HTTP ${res.status}`);
  }

  const body = (await res.json()) as { email: string; breaches: RawBreach[] };
  return {
    email: body.email ?? email,
    breaches: (body.breaches ?? []).map(normalizeBreach),
  };
}

/** The data classes that matter most when triaging a breach list. */
const SEVERE_CLASSES = [
  "passwords", "password hints", "security questions and answers",
  "social security numbers", "bank account numbers", "credit cards",
  "partial credit card data", "credit card cvv", "government issued ids",
  "passport numbers", "driver's licenses", "physical addresses",
  "date of birth", "phone numbers", "mother's maiden names",
  "biometric data", "health insurance information", "medical records",
];

export function severeClasses(breach: Breach): string[] {
  return breach.dataClasses.filter((c) => SEVERE_CLASSES.includes(c.toLowerCase()));
}

/** Distinct data classes across every breach, worst-first by frequency. */
export function aggregateClasses(breaches: Breach[]): { label: string; count: number; severe: boolean }[] {
  const counts = new Map<string, number>();
  for (const b of breaches) {
    for (const c of b.dataClasses) {
      counts.set(c, (counts.get(c) ?? 0) + 1);
    }
  }
  return [...counts.entries()]
    .map(([label, count]) => ({
      label,
      count,
      severe: SEVERE_CLASSES.includes(label.toLowerCase()),
    }))
    .sort((a, b) => {
      if (a.severe !== b.severe) return a.severe ? -1 : 1;
      return b.count - a.count;
    });
}
