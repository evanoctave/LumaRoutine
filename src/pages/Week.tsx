import { useState, type CSSProperties } from "react";
import { CATEGORIES, DAY_NAMES, GYM_NOTES, GYM_PLAN, WEEK } from "../data";
import { useNow, useTitle } from "../hooks";
import { fmt, nowMinutes } from "../time";

export default function Week() {
  useTitle("The Week 🪐 · What Is Evan Doing?");
  const now = useNow(30000);
  const today = now.getDay();
  const [selected, setSelected] = useState(today);
  const minute = nowMinutes(now);
  const isToday = selected === today;

  const blocks = (WEEK[selected] ?? []).filter((b) => !(b.cat === "sleep" && b.start === 0));
  const todayName = DAY_NAMES[today];

  return (
    <>
      <header className="hero">
        <h1><span className="glow">Work Week Galaxy</span></h1>
        <br></br>
      </header>

      <main>
        <section>
          <div className="day-tabs">
            {DAY_NAMES.map((n, i) => (
              <button
                key={n}
                className={`${i === selected ? "active" : ""} ${i === today ? "today" : ""}`}
                onClick={() => setSelected(i)}
              >{n.slice(0, 3)}</button>
            ))}
          </div>

          <div className="timeline">
            {blocks.map((b, i) => {
              const meta = CATEGORIES[b.cat];
              const past = isToday && minute >= b.end;
              const active = isToday && minute >= b.start && minute < b.end;
              const linePct = active ? ((minute - b.start) / (b.end - b.start)) * 100 : 0;
              return (
                <div
                  key={`${selected}-${i}`}
                  className={`tl-block ${past ? "past" : ""}`}
                  style={{ "--c": meta.color, animationDelay: `${Math.min(i * 40, 500)}ms` } as CSSProperties}
                >
                  {active && (
                    <div className="now-line" style={{ top: `${linePct}%` }}>
                      <span className="now-label">
                        ⭐ {now.toLocaleTimeString([], { hour: "numeric", minute: "2-digit" })}
                      </span>
                    </div>
                  )}
                  <div className="tl-time">
                    {fmt(b.start)}<br /><span style={{ opacity: 0.6 }}>{fmt(b.end)}</span>
                  </div>
                  <div>
                    <div className="tl-title">{meta.emoji} {b.label}</div>
                    {b.note && <div className="tl-note">{b.note}</div>}
                  </div>
                </div>
              );
            })}
          </div>

          <div className="legend">
            {Object.values(CATEGORIES).map((c) => (
              <span key={c.label}><i style={{ background: c.color }} />{c.label}</span>
            ))}
          </div>
        </section>

        <section className="block">
          <div className="eyebrow" style={{ textAlign: "center" }}>Push · Pull · Legs</div>
          <h2 style={{ textAlign: "center" }}>Hefty Hunk Galaxy</h2>
          <p className="muted" style={{ textAlign: "center", marginBottom: 20 }}>
            Six days a week, Sunday is the recovery planet. Tue/Thu stay light — baseball already loads the body.
          </p>
          <div className="gym-grid">
            {GYM_PLAN.map((g) => (
              <div key={g.day} className={`gym-card ${g.day === todayName ? "today-card" : ""}`}>
                <div className="gym-day">{g.day} · {g.when}</div>
                <div className="focus-tag">{g.focus} <small>{g.vibe}</small></div>
                <div className="gym-why">{g.why}</div>
                <table><tbody>
                  {g.exercises.map(([ex, sets]) => (
                    <tr key={ex}><td>{ex}</td><td>{sets}</td></tr>
                  ))}
                </tbody></table>
              </div>
            ))}
          </div>
          <ul className="note-list">
            {GYM_NOTES.map((n) => <li key={n}>{n}</li>)}
          </ul>
        </section>
      </main>
    </>
  );
}
