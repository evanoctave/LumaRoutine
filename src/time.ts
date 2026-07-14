import { WEEK, type Block } from "./data";

/** 750 → "12:30 PM" */
export function fmt(min: number): string {
  min = ((min % 1440) + 1440) % 1440;
  let h = Math.floor(min / 60);
  const m = min % 60;
  const ap = h >= 12 ? "PM" : "AM";
  h = h % 12 || 12;
  return m === 0 ? `${h}:00 ${ap}` : `${h}:${String(m).padStart(2, "0")} ${ap}`;
}

/** Minutes since midnight, with fractional seconds. */
export function nowMinutes(d: Date = new Date()): number {
  return d.getHours() * 60 + d.getMinutes() + d.getSeconds() / 60;
}

/** "2026-07-14" — local date, zero-padded so keys sort correctly. */
export function dateKey(d: Date = new Date()): string {
  return `${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, "0")}-${String(d.getDate()).padStart(2, "0")}`;
}

export function findBlock(day: number, min: number): Block | undefined {
  return (WEEK[day] ?? []).find((b) => min >= b.start && min < b.end);
}

export interface NextUp { block: Block; day: number; tomorrow: boolean }

/** Next non-sleep block after `min` today, else tomorrow's first. */
export function findNext(day: number, min: number): NextUp | undefined {
  const later = (WEEK[day] ?? []).find((b) => b.start > min && b.cat !== "sleep");
  if (later) return { block: later, day, tomorrow: false };
  const tomorrow = (day + 1) % 7;
  const first = (WEEK[tomorrow] ?? []).find((b) => b.cat !== "sleep");
  return first ? { block: first, day: tomorrow, tomorrow: true } : undefined;
}
