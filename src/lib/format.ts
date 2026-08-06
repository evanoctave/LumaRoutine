import type { Person } from "./types";

const MONTHS = [
  "January", "February", "March", "April", "May", "June",
  "July", "August", "September", "October", "November", "December",
];

/** "2019-04" -> "Apr 2019" */
export function ymShort(v: string | null): string {
  if (!v) return "Present";
  const [y, m] = v.split("-");
  const idx = parseInt(m, 10) - 1;
  const name = MONTHS[idx]?.slice(0, 3) ?? m;
  return `${name} ${y}`;
}

/** "2019-04" -> "April 2019" */
export function ymLong(v: string | null): string {
  if (!v) return "Present";
  const [y, m] = v.split("-");
  return `${MONTHS[parseInt(m, 10) - 1] ?? m} ${y}`;
}

export function fullName(p: Person): string {
  const parts = [p.first, p.middle ? `${p.middle}.` : null, p.last, p.suffix].filter(Boolean);
  return parts.join(" ");
}

export function initials(p: Person): string {
  return `${p.first[0] ?? ""}${p.last[0] ?? ""}`.toUpperCase();
}

export function money(n: number | null): string {
  if (n === null) return "—";
  return n.toLocaleString("en-US", { style: "currency", currency: "USD", maximumFractionDigits: 0 });
}

export function bornLabel(p: Person): string {
  return `${MONTHS[p.bornMonth - 1]} ${p.bornYear}`;
}

/** Years a span covers, for address-history duration labels. */
export function spanLabel(from: string, to: string | null): string {
  const [fy, fm] = from.split("-").map(Number);
  const now = new Date();
  const [ty, tm] = to ? to.split("-").map(Number) : [now.getFullYear(), now.getMonth() + 1];
  const months = (ty - fy) * 12 + (tm - fm);
  if (months < 1) return "under a month";
  if (months < 12) return `${months} mo`;
  const years = Math.floor(months / 12);
  const rem = months % 12;
  return rem === 0 ? `${years} yr` : `${years} yr ${rem} mo`;
}

export function pluralize(n: number, one: string, many?: string): string {
  return n === 1 ? `${n} ${one}` : `${n} ${many ?? one + "s"}`;
}
