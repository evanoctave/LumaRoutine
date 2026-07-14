import { GRADUATION_ESTIMATE, SEMESTERS, SEMESTER_NOTES, UNIT_CAP } from "../data";
import { useTitle } from "../hooks";
import { LaunchStarIcon } from "../components/LaunchStar";
import { centerOf, launchFlight } from "../components/LaunchFlight";

/* One real (public-domain NASA) planet per semester: leave Earth now,
   tour the system, land on the Moon at graduation. */
const FLIGHT_LEGS = [
  { img: "/img/earth.jpg", name: "EARTH", blurb: "Home orbit — the semester currently underway." },
  { img: "/img/mars.jpg", name: "MARS", blurb: "First jump — entering the EGEC belt." },
  { img: "/img/jupiter.jpg", name: "JUPITER", blurb: "Heavy-lift year — maximum gravity, hold trajectory." },
  { img: "/img/saturn.jpg", name: "SATURN", blurb: "Senior rings — Senior Project I ignition." },
  { img: "/img/moon.jpg", name: "THE MOON", blurb: "Landing site — one small step for Evan." },
];

function launchTo(id: string, btn: HTMLButtonElement) {
  const target = document.getElementById(id);
  const from = centerOf(btn);
  // Aim the flight at the next planet (clamped to the viewport edge if it's below the fold).
  const to = target
    ? (() => {
        const r = target.getBoundingClientRect();
        return { x: r.left + 60, y: Math.min(r.top + r.height / 2, window.innerHeight + 80) };
      })()
    : undefined;
  launchFlight({
    from,
    to,
    onMid: () => target?.scrollIntoView({ behavior: "smooth", block: "center" }),
  });
}

export default function Semesters() {
  useTitle("Semesters 🚀 · What Is Evan Doing?");
  const remainingUnits = SEMESTERS.filter((s) => !s.current).reduce((sum, s) => sum + s.units, 0);
  const daysOut = Math.max(0, Math.ceil((GRADUATION_ESTIMATE.getTime() - Date.now()) / 86400000));

  return (
    <>
      <header className="hero">
        <div className="eyebrow">Mission: B.S. Computer Engineering</div>
        <h1>Flight plan to <span className="glow">graduation</span></h1>
        <p className="muted">Five planets left, one per semester. Leave Earth now, tour the system, land on the Moon with a degree.</p>
      </header>

      <main>
        <div className="mission-stats">
          <span className="stat-chip">🪐 <b>{SEMESTERS.length}</b> planets left</span>
          <span className="stat-chip">⛽ <b>{remainingUnits}</b> units of fuel to burn</span>
          <span className="stat-chip">🛰️ T-minus <b>~{daysOut.toLocaleString()}</b> days</span>
        </div>

        <div className="sem-path">
          {SEMESTERS.map((s, i) => {
            const leg = FLIGHT_LEGS[i % FLIGHT_LEGS.length];
            return (
              <div key={s.name}>
                <div className={`sem-node ${s.current ? "current" : ""}`} id={`sem-${i}`} style={{ animationDelay: `${i * 80}ms` }}>
                  <div className="planet-col">
                    <div className="planet" style={{ backgroundImage: `url('${leg.img}')` }} role="img" aria-label={leg.name} />
                    <div className="planet-name">{leg.name}</div>
                    <div className="leg-label">LEG {i + 1}/{SEMESTERS.length}</div>
                  </div>
                  <div className="sem-card">
                    <div className="sem-head">
                      <h3>{s.name}</h3>
                      <span className="units">{s.units} units</span>
                      {s.tag && <span className="tag">{s.tag}</span>}
                    </div>
                    <div className="sem-blurb">{leg.blurb}</div>
                    <div className="course-chips">
                      {s.courses.map(([code, name], ci) => (
                        <span key={ci} className="course-chip"><b>{code}</b> <span>· {name}</span></span>
                      ))}
                    </div>
                    <div className="fuel"><i style={{ width: `${Math.round((s.units / UNIT_CAP) * 100)}%` }} /></div>
                    <div className="fuel-caption"><span>THRUST</span><span>{s.units} / {UNIT_CAP} unit cap</span></div>
                  </div>
                </div>
                {i < SEMESTERS.length - 1 && (
                  <div className="launch-connector">
                    <button
                      className="launch-btn"
                      aria-label={`Launch to ${SEMESTERS[i + 1].name}`}
                      onClick={(e) => launchTo(`sem-${i + 1}`, e.currentTarget)}
                    >
                      <LaunchStarIcon />
                    </button>
                    <span className="launch-hint">LAUNCH → {SEMESTERS[i + 1].name.toUpperCase()}</span>
                  </div>
                )}
              </div>
            );
          })}
        </div>

        <div className="landing-readout">
          <div className="eyebrow">🎓 Projected landing</div>
          <div className="big">Fall 2028</div>
          <div className="site">Touchdown site: The Moon 🌕</div>
          <div className="tminus-row">
            <div className="t-cell"><div className="t-num">{daysOut.toLocaleString()}</div><div className="t-lab">days out*</div></div>
            <div className="t-cell"><div className="t-num">{SEMESTERS.length - 1}</div><div className="t-lab">launches left</div></div>
            <div className="t-cell"><div className="t-num">{remainingUnits}</div><div className="t-lab">units to burn</div></div>
            <div className="t-cell"><div className="t-num">16.25</div><div className="t-lab">avg units/sem</div></div>
          </div>
          <div className="fine">*Estimated touchdown ~Dec 2028 — confirm the exact date with mission control (DegreeWorks / your advisor).</div>
          <div className="fine" style={{ marginTop: 6 }}>Secondary touchdown: May 2029</div>
        </div>

        <ul className="note-list" style={{ maxWidth: 760, margin: "24px auto 0" }}>
          {SEMESTER_NOTES.map((n) => <li key={n}>{n}</li>)}
        </ul>
      </main>
    </>
  );
}
