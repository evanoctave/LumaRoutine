import type { CSSProperties } from "react";
import { CATEGORIES, DAY_NAMES, type Category } from "../data";
import { useNow, useTitle } from "../hooks";
import { findBlock, findNext, fmt, nowMinutes } from "../time";
import OrbitDial from "../components/OrbitDial";

const DOING_VERBS: Record<Category, string> = {
  sleep: "Evan is (hopefully)",
  class: "Evan is sitting in",
  gym: "Evan is lifting —",
  baseball: "Evan is at",
  work: "Evan is clocked in —",
  meal: "Evan is eating —",
  travel: "Evan is en route —",
  routine: "Evan is doing his",
  iw: "Evan is grinding —",
  async: "Evan is studying —",
  free: "Evan is free —",
};

export default function Now() {
  useTitle("What Is Evan Doing? ⭐");
  const now = useNow(1000);
  const day = now.getDay();
  const minute = nowMinutes(now);
  const block = findBlock(day, Math.floor(minute));
  const next = findNext(day, Math.floor(minute));

  const meta = block ? CATEGORIES[block.cat] : undefined;
  const pct = block ? Math.min(100, ((minute - block.start) / (block.end - block.start)) * 100) : 0;
  const left = block ? Math.ceil(block.end - minute) : 0;

  return (
    <>
      <header className="hero">
        <img className="hero-mascot" src="/img/luma-yellow.png" alt="A yellow Luma" width={120} height={120} />
        <h1>What is <span className="mark">Evan</span> doing?</h1>
        <div className="clock">
          {DAY_NAMES[day]} · {now.toLocaleTimeString([], { hour: "numeric", minute: "2-digit", second: "2-digit" })}
        </div>
      </header>

      <main>
        <div className="now-card" style={{ "--now-color": meta?.color ?? "#8d93c8" } as CSSProperties} aria-live="polite">
          {block && meta ? (
            <>
              <div className="doing-emoji">{meta.emoji}</div>
              <div className="doing-verb">{DOING_VERBS[block.cat]}</div>
              <div className="doing-label">{block.label}</div>
              <div className="doing-time">{fmt(block.start)} – {fmt(block.end)}</div>
              {block.note && <div className="doing-note">{block.note}</div>}
              <span className="cat-chip">{meta.emoji} {meta.label}</span>
              <div className="progress-track"><div className="progress-fill" style={{ width: `${pct}%` }} /></div>
              <div className="progress-meta">
                <span>{Math.round(pct)}% through</span>
                <span>{left >= 60 ? `${Math.floor(left / 60)}h ${left % 60}m` : `${left}m`} left</span>
              </div>
            </>
          ) : (
            <>
              <div className="doing-emoji">🌌</div>
              <div className="doing-label">Off the map!</div>
              <div className="doing-time">Nothing scheduled right now</div>
            </>
          )}
        </div>

        <div className="next-up">
          {next ? (
            <>
              <span className="arrow">NEXT UP</span>
              <span>
                {next.tomorrow ? " (tomorrow)" : ""}--{" "}
                <b>{CATEGORIES[next.block.cat].emoji} {next.block.label}</b> at <b>{fmt(next.block.start)}</b>
              </span>
            </>
          ) : (
            <span>🌠 Nothing else on the map.</span>
          )}
        </div>

        <section className="dial-section">
          <img className="luma-float" src="/img/luma-blue.png" alt="" style={{ left: "6%", top: 30, animationDelay: "-2s" }} />
          <img className="luma-float" src="/img/luma-pink.png" alt="" style={{ right: "7%", bottom: 60, width: 44 }} />
          <div className="eyebrow">Today's orbit</div>
          <h2>The <span className="glow">Luma Timedial</span></h2>
          <p className="muted">A full spin of the dial is one day — the golden hand points at right now.</p>
          <OrbitDial day={day} minute={minute} />
          <div className="legend">
            {Object.values(CATEGORIES).map((c) => (
              <span key={c.label}><i style={{ background: c.color }} />{c.label}</span>
            ))}
          </div>
        </section>
      </main>
    </>
  );
}
