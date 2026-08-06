import { getPeople } from "./dataset";
import { nameEquivalent } from "./nicknames";
import type { MatchReason, Person, Query, SearchHit } from "./types";

const NOW_YEAR = 2026;

export function ageOf(p: Person): number {
  return NOW_YEAR - p.bornYear;
}

export function normalize(s: string): string {
  return s
    .toLowerCase()
    .normalize("NFD")
    .replace(/[\u0300-\u036f]/g, "")
    .replace(/[^a-z0-9 ]/g, " ")
    .replace(/\s+/g, " ")
    .trim();
}

export function digitsOnly(s: string): string {
  return s.replace(/\D/g, "");
}

/**
 * Emails keep their punctuation — running them through normalize() would strip
 * the "@" and the dots and nothing would ever match.
 */
export function normalizeEmail(s: string): string {
  return s.trim().toLowerCase().replace(/\s+/g, "");
}

/** Levenshtein distance, capped for speed — we only care about near-misses. */
function editDistance(a: string, b: string, cap = 3): number {
  if (a === b) return 0;
  if (Math.abs(a.length - b.length) > cap) return cap + 1;
  let prev = Array.from({ length: b.length + 1 }, (_, i) => i);
  for (let i = 1; i <= a.length; i++) {
    const curr = [i];
    let best = i;
    for (let j = 1; j <= b.length; j++) {
      const cost = a[i - 1] === b[j - 1] ? 0 : 1;
      curr[j] = Math.min(prev[j] + 1, curr[j - 1] + 1, prev[j - 1] + cost);
      best = Math.min(best, curr[j]);
    }
    if (best > cap) return cap + 1;
    prev = curr;
  }
  return prev[b.length];
}

/** 0-1 similarity for a single name token. */
function tokenScore(query: string, candidate: string): number {
  if (!query) return 0;
  if (query === candidate) return 1;
  if (nameEquivalent(query, candidate)) return 0.95;
  // A single letter is treated as an initial.
  if (query.length === 1) return candidate.startsWith(query) ? 0.7 : 0;
  if (candidate.startsWith(query)) return 0.82;
  const d = editDistance(query, candidate);
  if (d === 1) return 0.75;
  if (d === 2 && candidate.length > 5) return 0.55;
  return 0;
}

function allNameForms(p: Person): { first: string; last: string }[] {
  const forms = [{ first: normalize(p.first), last: normalize(p.last) }];
  for (const alias of p.aliases) {
    const parts = normalize(alias).split(" ").filter((t) => t.length > 0);
    if (parts.length >= 2) {
      forms.push({ first: parts[0], last: parts[parts.length - 1] });
    }
  }
  return forms;
}

function cityStateScore(
  p: Person,
  city: string,
  state: string,
): { score: number; reason: MatchReason | null } {
  if (!city && !state) return { score: 0, reason: null };
  const wantCity = normalize(city);
  const wantState = normalize(state);

  let best = 0;
  let bestAddr: (typeof p.addresses)[number] | null = null;
  let bestIsCurrent = false;

  p.addresses.forEach((addr, i) => {
    const cityHit = wantCity ? normalize(addr.city) === wantCity || normalize(addr.city).startsWith(wantCity) : true;
    const stateHit = wantState
      ? normalize(addr.state) === wantState || normalize(addr.county).includes(wantState)
      : true;
    if (!cityHit || !stateHit) return;
    // A current address is a stronger signal than one from fifteen years ago.
    const s = i === 0 ? 1 : 0.6;
    if (s > best) {
      best = s;
      bestAddr = addr;
      bestIsCurrent = i === 0;
    }
  });

  if (!bestAddr) return { score: 0, reason: null };
  const addr = bestAddr as (typeof p.addresses)[number];
  return {
    score: best,
    reason: {
      field: bestIsCurrent ? "Current location" : "Past location",
      detail: `${addr.city}, ${addr.state}`,
    },
  };
}

function searchByName(q: Extract<Query, { mode: "name" }>): SearchHit[] {
  const first = normalize(q.first);
  const last = normalize(q.last);
  if (!first && !last) return [];

  const ageMin = q.ageMin ? parseInt(q.ageMin, 10) : null;
  const ageMax = q.ageMax ? parseInt(q.ageMax, 10) : null;
  const hits: SearchHit[] = [];

  for (const person of getPeople()) {
    let nameScore = 0;
    let matchedForm: { first: string; last: string } | null = null;

    for (const form of allNameForms(person)) {
      const fs = first ? tokenScore(first, form.first) : 0;
      const ls = last ? tokenScore(last, form.last) : 0;
      // Both supplied: both must land. One supplied: that one carries it.
      let combined = 0;
      if (first && last) {
        if (fs > 0 && ls > 0) combined = fs * 0.45 + ls * 0.55;
      } else if (first) {
        combined = fs;
      } else {
        combined = ls;
      }
      if (combined > nameScore) {
        nameScore = combined;
        matchedForm = form;
      }
    }

    if (nameScore <= 0) continue;

    const age = ageOf(person);
    if (ageMin !== null && !Number.isNaN(ageMin) && age < ageMin) continue;
    if (ageMax !== null && !Number.isNaN(ageMax) && age > ageMax) continue;

    const loc = cityStateScore(person, q.city, q.state);
    // Filtering on a location the person has no tie to should exclude them.
    if ((q.city || q.state) && loc.score === 0) continue;

    const reasons: MatchReason[] = [];
    const displayName = `${person.first} ${person.last}`;
    const viaAlias =
      matchedForm !== null &&
      (matchedForm.first !== normalize(person.first) || matchedForm.last !== normalize(person.last));
    reasons.push({
      field: viaAlias ? "Name (alias)" : "Name",
      detail: viaAlias ? `matched an alias of ${displayName}` : displayName,
    });
    if (loc.reason) reasons.push(loc.reason);
    if (ageMin !== null || ageMax !== null) {
      reasons.push({ field: "Age", detail: `${age} years old` });
    }

    // Score as a weighted average over the fields the user actually supplied.
    // Fixed weights would make the location component unreachable — and cap an
    // exact full-name match at 78% — whenever no city or state was given.
    const askedLocation = Boolean(q.city || q.state);
    const nameWeight = 0.78;
    const locWeight = askedLocation ? 0.22 : 0;
    const weighted = (nameScore * nameWeight + loc.score * locWeight) / (nameWeight + locWeight);
    // A name with nothing to pin it to is never a certainty: plenty of people
    // share one. Only a corroborating location can reach the top of the range.
    const ceiling = askedLocation ? 100 : 96;
    const score = Math.round(Math.min(ceiling, weighted * 100));
    hits.push({ person, score, reasons });
  }

  return rank(hits);
}

function searchByPhone(q: Extract<Query, { mode: "phone" }>): SearchHit[] {
  const want = digitsOnly(q.phone);
  if (want.length < 7) return [];
  const hits: SearchHit[] = [];
  for (const person of getPeople()) {
    for (const phone of person.phones) {
      const have = digitsOnly(phone.number);
      const exact = have === want || have.endsWith(want);
      if (!exact) continue;
      hits.push({
        person,
        score: have === want ? 99 : 86,
        reasons: [
          { field: "Phone", detail: `${phone.number} · ${phone.type} · ${phone.carrier}` },
          { field: "Last reported", detail: phone.lastReported },
        ],
      });
      break;
    }
  }
  return rank(hits);
}

function searchByEmail(q: Extract<Query, { mode: "email" }>): SearchHit[] {
  const want = normalizeEmail(q.email);
  if (want.length < 3) return [];
  const hits: SearchHit[] = [];
  for (const person of getPeople()) {
    for (const email of person.emails) {
      const have = email.address.toLowerCase();
      const exact = have === want;
      const partial = !exact && have.includes(want) && want.length >= 5;
      if (!exact && !partial) continue;
      hits.push({
        person,
        score: exact ? 98 : 72,
        reasons: [
          { field: "Email", detail: email.address },
          ...(email.breached
            ? [{ field: "Exposure", detail: "seen in a known credential dump" }]
            : []),
        ],
      });
      break;
    }
  }
  return rank(hits);
}

function searchByAddress(q: Extract<Query, { mode: "address" }>): SearchHit[] {
  const wantLine = normalize(q.line1);
  const wantCity = normalize(q.city);
  const wantState = normalize(q.state);
  if (!wantLine && !wantCity) return [];

  const hits: SearchHit[] = [];
  for (const person of getPeople()) {
    person.addresses.forEach((addr, i) => {
      if (hits.some((h) => h.person.id === person.id)) return;
      const line = normalize(addr.line1);
      const lineHit = wantLine ? line === wantLine || line.includes(wantLine) : true;
      const cityHit = wantCity ? normalize(addr.city).startsWith(wantCity) : true;
      const stateHit = wantState ? normalize(addr.state) === wantState : true;
      if (!lineHit || !cityHit || !stateHit) return;

      const current = i === 0;
      hits.push({
        person,
        score: current ? (wantLine ? 96 : 74) : wantLine ? 80 : 58,
        reasons: [
          {
            field: current ? "Current address" : "Past address",
            detail: `${addr.line1}, ${addr.city}, ${addr.state} ${addr.zip}`,
          },
          ...(current ? [] : [{ field: "Resided", detail: `${addr.from} – ${addr.to ?? "present"}` }]),
        ],
      });
    });
  }
  return rank(hits);
}

function rank(hits: SearchHit[]): SearchHit[] {
  return hits.sort((a, b) => {
    if (b.score !== a.score) return b.score - a.score;
    const an = `${a.person.last} ${a.person.first}`;
    const bn = `${b.person.last} ${b.person.first}`;
    return an.localeCompare(bn);
  });
}

export function runSearch(q: Query): SearchHit[] {
  switch (q.mode) {
    case "name": return searchByName(q);
    case "phone": return searchByPhone(q);
    case "email": return searchByEmail(q);
    case "address": return searchByAddress(q);
  }
}

export function isQueryEmpty(q: Query): boolean {
  switch (q.mode) {
    case "name": return !q.first.trim() && !q.last.trim();
    case "phone": return digitsOnly(q.phone).length < 7;
    case "email": return q.email.trim().length < 3;
    case "address": return !q.line1.trim() && !q.city.trim();
  }
}
