import type { BrokerProgress, ExposureProfile, ListingStatus } from "./types";

const PROFILE_KEY = "veritrace.exposure.profile.v1";
const PROGRESS_KEY = "veritrace.exposure.progress.v1";

export const EMPTY_PROFILE: ExposureProfile = {
  first: "", last: "", city: "", state: "", email: "", phone: "",
};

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
    // Private browsing or a full quota shouldn't break the page.
  }
}

export function getProfile(): ExposureProfile {
  return { ...EMPTY_PROFILE, ...read<Partial<ExposureProfile>>(PROFILE_KEY, {}) };
}

export function saveProfile(p: ExposureProfile): void {
  write(PROFILE_KEY, p);
}

export function clearProfile(): void {
  try {
    localStorage.removeItem(PROFILE_KEY);
  } catch {
    /* ignore */
  }
}

export type ProgressMap = Record<string, BrokerProgress>;

export function getProgress(): ProgressMap {
  return read<ProgressMap>(PROGRESS_KEY, {});
}

const FOLLOW_UP_DAYS = 14;

function isoDate(d: Date): string {
  return d.toISOString().slice(0, 10);
}

export function setStatus(brokerId: string, status: ListingStatus): ProgressMap {
  const all = getProgress();
  const existing = all[brokerId];
  const now = new Date();
  // Requesting a removal is the only status with a natural deadline: brokers
  // routinely ignore the first request, and listings reappear.
  const followUp =
    status === "requested"
      ? isoDate(new Date(now.getTime() + FOLLOW_UP_DAYS * 86400000))
      : null;
  all[brokerId] = {
    status,
    updated: isoDate(now),
    followUp,
    note: existing?.note ?? "",
  };
  write(PROGRESS_KEY, all);
  return all;
}

export function setProgressNote(brokerId: string, note: string): ProgressMap {
  const all = getProgress();
  const existing = all[brokerId];
  all[brokerId] = {
    status: existing?.status ?? "unchecked",
    updated: existing?.updated ?? isoDate(new Date()),
    followUp: existing?.followUp ?? null,
    note,
  };
  write(PROGRESS_KEY, all);
  return all;
}

export function clearProgress(): void {
  write(PROGRESS_KEY, {});
}

export function progressFor(all: ProgressMap, brokerId: string): BrokerProgress {
  return all[brokerId] ?? { status: "unchecked", updated: "", followUp: null, note: "" };
}

/** Requests that are past their follow-up date and probably need chasing. */
export function overdue(all: ProgressMap): string[] {
  const today = isoDate(new Date());
  return Object.entries(all)
    .filter(([, p]) => p.status === "requested" && p.followUp !== null && p.followUp <= today)
    .map(([id]) => id);
}

export interface ExposureTally {
  listed: number;
  removed: number;
  requested: number;
  notListed: number;
  unchecked: number;
  checked: number;
  total: number;
}

export function tally(all: ProgressMap, brokerIds: string[]): ExposureTally {
  let listed = 0, removed = 0, requested = 0, notListed = 0, unchecked = 0;
  for (const id of brokerIds) {
    switch (progressFor(all, id).status) {
      case "listed": listed++; break;
      case "removed": removed++; break;
      case "requested": requested++; break;
      case "not-listed": notListed++; break;
      default: unchecked++;
    }
  }
  return {
    listed, removed, requested, notListed, unchecked,
    checked: brokerIds.length - unchecked,
    total: brokerIds.length,
  };
}

export const STATUS_LABELS: Record<ListingStatus, string> = {
  unchecked: "Not checked",
  listed: "Listed",
  "not-listed": "Not listed",
  requested: "Removal requested",
  removed: "Removed",
};
