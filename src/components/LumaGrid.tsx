import type { RoutineLog } from "../hooks";
import { dateKey } from "../time";

const WEEKS = 16; // ~4 months of history

type CellState = "none" | "half" | "full";

/** Simplified Luma silhouette — outline when empty, gold + eyes when the day is complete. */
function LumaShape({ state }: { state: CellState }) {
  return (
    <svg viewBox="0 0 24 24" aria-hidden="true">
      <path
        className="luma-shape"
        d="M12 2.2 L14.6 8.6 L21.4 9.2 L16.2 13.6 L17.9 20.4 L12 16.6 L6.1 20.4 L7.8 13.6 L2.6 9.2 L9.4 8.6 Z"
        strokeLinejoin="round"
      />
      {state === "full" && (
        <>
          <ellipse className="luma-eye" cx="10.4" cy="11" rx="0.9" ry="1.7" />
          <ellipse className="luma-eye" cx="13.6" cy="11" rx="0.9" ry="1.7" />
        </>
      )}
    </svg>
  );
}

interface Props {
  log: RoutineLog;
  morningTotal: number;
  nightTotal: number;
}

/** GitHub-style contribution grid: one Luma per day, lit when both
    routines were fully completed. Columns are weeks, rows Sun–Sat. */
export default function LumaGrid({ log, morningTotal, nightTotal }: Props) {
  const today = new Date();
  const todayKey = dateKey(today);

  const stateOf = (key: string): CellState => {
    const e = log[key];
    if (!e) return "none";
    const m = e.morning.length >= morningTotal;
    const n = e.night.length >= nightTotal;
    if (m && n) return "full";
    if (e.morning.length > 0 || e.night.length > 0) return "half";
    return "none";
  };

  // Build day cells: start on the Sunday WEEKS-1 weeks back, end today.
  const start = new Date(today);
  start.setDate(start.getDate() - start.getDay() - (WEEKS - 1) * 7);
  const cells: { key: string; state: CellState; date: Date }[] = [];
  for (let d = new Date(start); d <= today; d.setDate(d.getDate() + 1)) {
    const date = new Date(d);
    const key = dateKey(date);
    cells.push({ key, state: stateOf(key), date });
  }

  // Stats: total full days + current streak (ending today or yesterday).
  const fullDays = cells.filter((c) => c.state === "full").length;
  let streak = 0;
  const cursor = new Date(today);
  if (stateOf(todayKey) !== "full") cursor.setDate(cursor.getDate() - 1); // today isn't over yet
  while (stateOf(dateKey(cursor)) === "full") {
    streak++;
    cursor.setDate(cursor.getDate() - 1);
  }

  const label = (c: { date: Date; state: CellState }) =>
    `${c.date.toLocaleDateString([], { weekday: "short", month: "short", day: "numeric" })} — ${
      c.state === "full" ? "both routines complete ⭐" : c.state === "half" ? "partially done" : "no steps logged"
    }`;

  return (
    <div className="luma-grid-card">
      <h3 style={{ textAlign: "center" }}>Luma Log ✨</h3>
      <p className="muted" style={{ textAlign: "center", fontSize: ".85rem", marginTop: 4 }}>
        Finish both routines in a day and a Luma wakes up.
      </p>
      <div className="luma-grid-scroll">
        <div className="luma-grid">
          {cells.map((c) => (
            <div
              key={c.key}
              className={`luma-cell ${c.state} ${c.key === todayKey ? "today-cell" : ""}`}
              title={label(c)}
            >
              <LumaShape state={c.state} />
            </div>
          ))}
        </div>
      </div>
      <div className="grid-stats">
        <span>🔥 Current streak: <b>{streak}</b> day{streak === 1 ? "" : "s"}</span>
        <span>⭐ Lumas woken: <b>{fullDays}</b></span>
      </div>
      <div className="grid-legend">
        <span className="luma-cell none"><LumaShape state="none" /></span> not yet
        <span className="luma-cell half"><LumaShape state="half" /></span> partial
        <span className="luma-cell full"><LumaShape state="full" /></span> both done
      </div>
    </div>
  );
}
