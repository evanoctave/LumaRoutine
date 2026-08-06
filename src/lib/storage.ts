import type { Query } from "./types";

const SAVED_KEY = "veritrace.saved.v1";
const RECENT_KEY = "veritrace.recent.v1";
const MAX_RECENT = 8;

export interface SavedReport {
  personId: string;
  name: string;
  location: string;
  savedAt: number;
  note: string;
}

export interface RecentSearch {
  query: Query;
  label: string;
  hitCount: number;
  at: number;
}

function read<T>(key: string, fallback: T): T {
  try {
    const raw = localStorage.getItem(key);
    return raw ? (JSON.parse(raw) as T) : fallback;
  } catch {
    return fallback;
  }
}

function write(key: string, value: unknown): void {
  try {
    localStorage.setItem(key, JSON.stringify(value));
  } catch {
    // Private-mode or quota failures shouldn't break the page.
  }
}

export function getSaved(): SavedReport[] {
  return read<SavedReport[]>(SAVED_KEY, []).sort((a, b) => b.savedAt - a.savedAt);
}

export function isSaved(personId: string): boolean {
  return getSaved().some((s) => s.personId === personId);
}

export function saveReport(entry: Omit<SavedReport, "savedAt" | "note"> & { note?: string }): void {
  const current = getSaved().filter((s) => s.personId !== entry.personId);
  write(SAVED_KEY, [...current, { ...entry, note: entry.note ?? "", savedAt: Date.now() }]);
}

export function unsaveReport(personId: string): void {
  write(SAVED_KEY, getSaved().filter((s) => s.personId !== personId));
}

export function setNote(personId: string, note: string): void {
  write(SAVED_KEY, getSaved().map((s) => (s.personId === personId ? { ...s, note } : s)));
}

export function getRecent(): RecentSearch[] {
  return read<RecentSearch[]>(RECENT_KEY, []);
}

export function pushRecent(entry: Omit<RecentSearch, "at">): void {
  const current = getRecent().filter((r) => r.label !== entry.label);
  write(RECENT_KEY, [{ ...entry, at: Date.now() }, ...current].slice(0, MAX_RECENT));
}

export function clearRecent(): void {
  write(RECENT_KEY, []);
}
