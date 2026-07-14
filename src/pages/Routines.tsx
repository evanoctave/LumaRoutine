import { MORNING_ROUTINE, NIGHTLY_ROUTINE, type Routine } from "../data";
import { stepCounts, useRoutineLog, useTitle, type DayEntry } from "../hooks";
import { dateKey } from "../time";
import LumaGrid from "../components/LumaGrid";

interface PanelProps {
  routine: Routine;
  kind: keyof DayEntry;
  className: string;
  luma: string;
  emoji: string;
  done: number[];
  counts: number[];
  onChange: (steps: number[]) => void;
}

function RoutinePanel({ routine, className, luma, emoji, done, counts, onChange }: Omit<PanelProps, "kind">) {
  const toggle = (i: number) =>
    onChange(done.includes(i) ? done.filter((x) => x !== i) : [...done, i]);

  const total = routine.steps.length;
  return (
    <div className={`routine-panel ${className}`}>
      <img className="panel-luma" src={luma} alt="" />
      <h2>{emoji} {routine.title}</h2>
      <p className="r-sub">{routine.subtitle}</p>
      {routine.steps.map(([name, detail], i) => {
        const isDone = done.includes(i);
        return (
          <div
            key={name}
            className={`step ${isDone ? "done" : ""}`}
            role="checkbox"
            aria-checked={isDone}
            tabIndex={0}
            onClick={() => toggle(i)}
            onKeyDown={(e) => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); toggle(i); } }}
          >
            <div className="orb">✓</div>
            <div>
              <div className="step-name">{i + 1}. {name}</div>
              <div className="step-detail">{detail}</div>
            </div>
            <span className="step-count" title={`Completed ${counts[i]} time${counts[i] === 1 ? "" : "s"} all-time`}>
              ×{counts[i]}
            </span>
          </div>
        );
      })}
      <div className="routine-progress">
        {done.length === total ? "⭐ All done — power star get! ⭐" : `${done.length} / ${total} steps done today`}
      </div>
      <button className="reset-btn" onClick={() => onChange([])}>Reset today</button>
    </div>
  );
}

export default function Routines() {
  useTitle("Routines 🌙 · What Is Evan Doing?");
  const { log, setSteps } = useRoutineLog();
  const today = dateKey();
  const entry = log[today] ?? { morning: [], night: [] };

  const morningCounts = stepCounts(log, "morning", MORNING_ROUTINE.steps.length);
  const nightCounts = stepCounts(log, "night", NIGHTLY_ROUTINE.steps.length);

  return (
    <>
      <header className="hero">
        <h1>Daily <span className="glow">Routines</span></h1>
        <p className="muted">Tap a step to check it off — every completion is logged, and a Luma lights up for each fully-completed day.</p>
      </header>

      <main>
        <div className="routine-cols">
          <RoutinePanel
            routine={MORNING_ROUTINE}
            className="morning"
            luma="/img/luma-yellow.png"
            emoji="☀️"
            done={entry.morning}
            counts={morningCounts}
            onChange={(steps) => setSteps(today, "morning", steps)}
          />
          <RoutinePanel
            routine={NIGHTLY_ROUTINE}
            className="night"
            luma="/img/luma-blue.png"
            emoji="🌙"
            done={entry.night}
            counts={nightCounts}
            onChange={(steps) => setSteps(today, "night", steps)}
          />
        </div>

        <LumaGrid
          log={log}
          morningTotal={MORNING_ROUTINE.steps.length}
          nightTotal={NIGHTLY_ROUTINE.steps.length}
        />

        
      </main>
    </>
  );
}
