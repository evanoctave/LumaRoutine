import { useEffect, useState } from "react";

/** Re-renders on an interval; returns the current Date. */
export function useNow(intervalMs = 1000): Date {
  const [now, setNow] = useState(() => new Date());
  useEffect(() => {
    const id = setInterval(() => setNow(new Date()), intervalMs);
    return () => clearInterval(id);
  }, [intervalMs]);
  return now;
}

/** Sets the browser-tab title while the page is mounted. */
export function useTitle(title: string): void {
  useEffect(() => {
    document.title = title;
  }, [title]);
}

/* ---------- Routine log ----------
   One record per calendar day: which step indices were completed
   in each routine. Everything else (counts, streaks, the Luma
   grid) is derived from this. */
export interface DayEntry { morning: number[]; night: number[] }
export type RoutineLog = Record<string, DayEntry>;

const LOG_KEY = "wied-log-v1";

function loadLog(): RoutineLog {
  try {
    return JSON.parse(localStorage.getItem(LOG_KEY) ?? "{}") as RoutineLog;
  } catch {
    return {};
  }
}

export function useRoutineLog(): {
  log: RoutineLog;
  setSteps: (day: string, kind: keyof DayEntry, steps: number[]) => void;
} {
  const [log, setLog] = useState<RoutineLog>(loadLog);
  const setSteps = (day: string, kind: keyof DayEntry, steps: number[]) => {
    setLog((prev) => {
      const entry: DayEntry = prev[day] ?? { morning: [], night: [] };
      const next = { ...prev, [day]: { ...entry, [kind]: steps } };
      localStorage.setItem(LOG_KEY, JSON.stringify(next));
      return next;
    });
  };
  return { log, setSteps };
}

/** Lifetime completion count for each step index of a routine. */
export function stepCounts(log: RoutineLog, kind: keyof DayEntry, totalSteps: number): number[] {
  const counts = new Array<number>(totalSteps).fill(0);
  for (const entry of Object.values(log)) {
    for (const i of entry[kind]) if (i < totalSteps) counts[i]++;
  }
  return counts;
}
