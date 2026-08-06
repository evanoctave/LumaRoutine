import { useEffect, useMemo, useState } from "react";
import { BROKERS, REGISTRIES } from "../lib/exposure/brokers";
import { MANUAL_CHECKS, buildProbes } from "../lib/exposure/queries";
import { checkPassword, passwordVerdict } from "../lib/exposure/pwned";
import { UnconfiguredError, aggregateClasses, lookupBreaches, severeClasses } from "../lib/exposure/breaches";
import {
  EMPTY_PROFILE, STATUS_LABELS, clearProgress, getProfile, getProgress, overdue,
  progressFor, saveProfile, setProgressNote, setStatus, tally,
  type ProgressMap,
} from "../lib/exposure/profile";
import type {
  BreachLookup, Broker, ExposureProfile, ListingStatus, PasswordLookup,
} from "../lib/exposure/types";

const STATUSES: ListingStatus[] = ["unchecked", "listed", "not-listed", "requested", "removed"];

export default function Exposure() {
  const [profile, setProfile] = useState<ExposureProfile>(EMPTY_PROFILE);
  const [draft, setDraft] = useState<ExposureProfile>(EMPTY_PROFILE);
  const [progress, setProgress] = useState<ProgressMap>({});
  const [started, setStarted] = useState(false);

  useEffect(() => {
    const saved = getProfile();
    setProfile(saved);
    setDraft(saved);
    setProgress(getProgress());
    if (saved.first || saved.last) setStarted(true);
  }, []);

  const probes = useMemo(() => buildProbes(profile), [profile]);
  const brokerIds = useMemo(() => BROKERS.map((b) => b.id), []);
  const counts = useMemo(() => tally(progress, brokerIds), [progress, brokerIds]);
  const late = useMemo(() => overdue(progress), [progress]);

  function begin(e: React.FormEvent) {
    e.preventDefault();
    setProfile(draft);
    saveProfile(draft);
    setStarted(true);
  }

  function updateStatus(id: string, status: ListingStatus) {
    setProgress(setStatus(id, status));
  }

  function updateNote(id: string, note: string) {
    setProgress(setProgressNote(id, note));
  }

  function resetAll() {
    clearProgress();
    setProgress({});
  }

  const hasName = Boolean(profile.first.trim() && profile.last.trim());

  return (
    <div className="exposure">
      <header className="xhead">
        <h1>Check your own exposure</h1>
        <p>
          Enter your details and this walks you through what is publicly findable about
          you, which data brokers are publishing it, and how to get each listing pulled.
          Everything you type stays in this browser — the only things that ever leave are
          a breach lookup for the email you enter, and a five-character hash prefix if you
          test a password.
        </p>
      </header>

      <form className="panel xform" onSubmit={begin}>
        <div className="xform__grid">
          <Field label="First name">
            <input value={draft.first} onChange={(e) => setDraft({ ...draft, first: e.target.value })}
                   placeholder="Your first name" autoComplete="off" />
          </Field>
          <Field label="Last name">
            <input value={draft.last} onChange={(e) => setDraft({ ...draft, last: e.target.value })}
                   placeholder="Your last name" autoComplete="off" />
          </Field>
          <Field label="City">
            <input value={draft.city} onChange={(e) => setDraft({ ...draft, city: e.target.value })}
                   placeholder="Optional" autoComplete="off" />
          </Field>
          <Field label="State">
            <input value={draft.state} onChange={(e) => setDraft({ ...draft, state: e.target.value })}
                   placeholder="e.g. CA" maxLength={2} autoComplete="off" />
          </Field>
          <Field label="Email (optional)">
            <input value={draft.email} onChange={(e) => setDraft({ ...draft, email: e.target.value })}
                   placeholder="you@example.com" inputMode="email" autoComplete="off" />
          </Field>
          <Field label="Phone (optional)">
            <input value={draft.phone} onChange={(e) => setDraft({ ...draft, phone: e.target.value })}
                   placeholder="(555) 123-4567" inputMode="tel" autoComplete="off" />
          </Field>
        </div>
        <button className="btn btn--primary" type="submit"
                disabled={!draft.first.trim() || !draft.last.trim()}>
          {started ? "Update details" : "Start the scan"}
        </button>
      </form>

      {!started ? (
        <div className="panel xintro">
          <h2>What this does and doesn't do</h2>
          <ul>
            <li>
              <strong>It doesn't scrape anyone.</strong> Broker sites forbid automated access
              and block it from browsers anyway. Instead you get one-click links straight to
              your likely listing on each site, and you look with your own eyes.
            </li>
            <li>
              <strong>It tracks the removals.</strong> The tedious part of this is not finding
              the listings, it's remembering which of two dozen opt-outs you filed and which
              ones ignored you. Status and follow-up dates are kept per broker.
            </li>
            <li>
              <strong>The breach and password checks are real.</strong> Those have proper APIs,
              so they run for actual results rather than links.
            </li>
          </ul>
        </div>
      ) : (
        <>
          <section className="xscore">
            <div className="xscore__tiles">
              <Tile n={counts.listed} label="listed" tone={counts.listed > 0 ? "bad" : "neutral"} />
              <Tile n={counts.requested} label="removal requested" tone="warn" />
              <Tile n={counts.removed} label="removed" tone="ok" />
              <Tile n={counts.notListed} label="not listed" tone="ok" />
              <Tile n={counts.unchecked} label="still to check" tone="neutral" />
            </div>
            <p className="hint">
              {counts.checked} of {counts.total} brokers checked.
              {late.length > 0 && (
                <>
                  {" "}
                  <strong>{late.length} removal {late.length === 1 ? "request is" : "requests are"} past
                  the two-week mark</strong> and worth chasing — brokers routinely ignore the first one.
                </>
              )}
            </p>
            {counts.checked > 0 && (
              <button className="linkish" onClick={resetAll}>Reset all tracking</button>
            )}
          </section>

          <BreachCheck email={profile.email} />

          <PasswordCheck />

          {hasName && (
            <section className="rsection">
              <h2>Searches worth running on yourself</h2>
              <p className="hint">
                These open in a new tab. Look at them logged out, or in a private window —
                your own logged-in results are personalised and not what a stranger sees.
              </p>
              <ul className="probes">
                {probes.map((probe, i) => (
                  <li key={i}>
                    <a href={probe.url} target="_blank" rel="noreferrer noopener">
                      <span className="probes__engine">{probe.engine}</span>
                      <strong>{probe.label}</strong>
                    </a>
                    <p>{probe.why}</p>
                  </li>
                ))}
              </ul>
            </section>
          )}

          <section className="rsection">
            <h2>Data brokers</h2>
            <p className="hint">
              Open each listing, see whether you're there, then set the status. Opt-out URLs
              and page layouts change often — if a link is dead, search the site's name plus
              "opt out". Removals commonly need an email confirmation, and listings can
              reappear months later.
            </p>
            <ul className="brokers">
              {BROKERS.map((broker) => (
                <BrokerRow
                  key={broker.id}
                  broker={broker}
                  profile={profile}
                  progress={progressFor(progress, broker.id)}
                  overdue={late.includes(broker.id)}
                  onStatus={(s) => updateStatus(broker.id, s)}
                  onNote={(n) => updateNote(broker.id, n)}
                />
              ))}
            </ul>
          </section>

          <section className="rsection">
            <h2>Bulk routes and official registries</h2>
            <p className="hint">
              Better leverage than one form at a time, where you're eligible.
            </p>
            <ul className="registries">
              {REGISTRIES.map((r) => (
                <li key={r.name}>
                  <a href={r.url} target="_blank" rel="noreferrer noopener"><strong>{r.name}</strong></a>
                  <span className="tag tag--muted">{r.who}</span>
                  <p>{r.what}</p>
                </li>
              ))}
            </ul>
          </section>

          <section className="rsection">
            <h2>Also worth doing by hand</h2>
            <ul className="registries">
              {MANUAL_CHECKS.map((c) => (
                <li key={c.label}>
                  <a href={c.url} target="_blank" rel="noreferrer noopener"><strong>{c.label}</strong></a>
                  <p>{c.what}</p>
                </li>
              ))}
            </ul>
          </section>
        </>
      )}
    </div>
  );
}

function BreachCheck({ email }: { email: string }) {
  const [result, setResult] = useState<BreachLookup>({ state: "idle" });

  async function run() {
    if (!email.trim()) return;
    setResult({ state: "loading" });
    try {
      const res = await lookupBreaches(email.trim());
      setResult({ state: "done", email: res.email, breaches: res.breaches });
    } catch (err) {
      if (err instanceof UnconfiguredError) {
        setResult({ state: "unconfigured", message: err.message });
      } else {
        setResult({ state: "error", message: err instanceof Error ? err.message : String(err) });
      }
    }
  }

  const classes = result.state === "done" ? aggregateClasses(result.breaches) : [];

  return (
    <section className="rsection">
      <h2>Breach exposure</h2>
      {!email.trim() ? (
        <p className="hint">Add an email address above to check it against known breaches.</p>
      ) : (
        <>
          <p className="hint">
            Checks <strong>{email}</strong> against Have I Been Pwned's breach corpus. The address
            is sent to this app's own server, which forwards it to HIBP with an API key — it is
            not stored.
          </p>
          <button className="btn btn--primary" onClick={run} disabled={result.state === "loading"}>
            {result.state === "loading" ? "Checking…" : "Check this address"}
          </button>
        </>
      )}

      {result.state === "unconfigured" && (
        <div className="notice notice--warn">
          <strong>Not configured.</strong> {result.message} You can run the same lookup free on{" "}
          <a href="https://haveibeenpwned.com" target="_blank" rel="noreferrer noopener">
            haveibeenpwned.com
          </a>.
        </div>
      )}

      {result.state === "error" && (
        <div className="notice notice--bad"><strong>Lookup failed.</strong> {result.message}</div>
      )}

      {result.state === "done" && result.breaches.length === 0 && (
        <div className="notice notice--ok">
          <strong>No breaches found for {result.email}.</strong> That covers the breaches HIBP has
          loaded — not every breach is public or known, so treat it as good news rather than proof.
        </div>
      )}

      {result.state === "done" && result.breaches.length > 0 && (
        <>
          <div className="notice notice--bad">
            <strong>
              Found in {result.breaches.length} {result.breaches.length === 1 ? "breach" : "breaches"}.
            </strong>{" "}
            Change the password on anything listed here that you still use, and stop reusing it
            anywhere else.
          </div>

          <h4 className="subhead">What was exposed across all of them</h4>
          <ul className="classes">
            {classes.map((c) => (
              <li key={c.label} className={c.severe ? "is-severe" : undefined}>
                {c.label}
                <em>{c.count}×</em>
              </li>
            ))}
          </ul>

          <h4 className="subhead">Breach by breach</h4>
          <ul className="breaches">
            {result.breaches.map((b) => {
              const severe = severeClasses(b);
              return (
                <li key={b.name}>
                  <div className="breaches__head">
                    <strong>{b.title}</strong>
                    {b.domain && <span className="muted">{b.domain}</span>}
                    {!b.isVerified && <span className="tag tag--warn">Unverified</span>}
                    {b.isFabricated && <span className="tag tag--warn">Possibly fabricated</span>}
                    {b.isSensitive && <span className="tag tag--warn">Sensitive</span>}
                  </div>
                  <p className="breaches__meta">
                    Breached {b.breachDate || "unknown date"} · {b.pwnCount.toLocaleString()} accounts
                  </p>
                  <p>{b.description}</p>
                  <p className="breaches__classes">
                    {b.dataClasses.map((c) => (
                      <span key={c} className={severe.includes(c) ? "chip chip--severe" : "chip"}>{c}</span>
                    ))}
                  </p>
                </li>
              );
            })}
          </ul>
        </>
      )}
    </section>
  );
}

function PasswordCheck() {
  const [password, setPassword] = useState("");
  const [result, setResult] = useState<PasswordLookup>({ state: "idle" });

  async function run(e: React.FormEvent) {
    e.preventDefault();
    if (!password) return;
    setResult({ state: "loading" });
    try {
      const res = await checkPassword(password);
      setResult({ state: "done", ...res });
    } catch (err) {
      setResult({ state: "error", message: err instanceof Error ? err.message : String(err) });
    }
  }

  const verdict = result.state === "done" ? passwordVerdict(result.count) : null;

  return (
    <section className="rsection">
      <h2>Password exposure</h2>
      <p className="hint">
        The password is hashed here in the browser, and only the first five characters of that
        hash are sent. The service returns every leaked hash sharing those five characters —
        hundreds of them — and the match is done locally. It never receives your password, or
        enough of the hash to work out which one you asked about.
      </p>
      <form className="xpw" onSubmit={run}>
        <label className="field field--grow">
          <span className="field__label">Password to test</span>
          <input
            type="password"
            value={password}
            onChange={(e) => { setPassword(e.target.value); setResult({ state: "idle" }); }}
            placeholder="Type or paste a password"
            autoComplete="off"
          />
        </label>
        <button className="btn btn--primary" type="submit" disabled={!password || result.state === "loading"}>
          {result.state === "loading" ? "Checking…" : "Check"}
        </button>
      </form>

      {result.state === "error" && (
        <div className="notice notice--bad">
          <strong>Lookup failed.</strong> {result.message}
        </div>
      )}

      {result.state === "done" && verdict && (
        <>
          <div className={`notice notice--${verdict.level}`}>
            <strong>{verdict.title}.</strong> {verdict.body}
          </div>
          <p className="hint">
            Sent <code>{result.prefixSent}</code> · compared against {result.suffixesChecked.toLocaleString()}{" "}
            returned hashes locally.
          </p>
        </>
      )}
    </section>
  );
}

function BrokerRow({
  broker, profile, progress, overdue, onStatus, onNote,
}: {
  broker: Broker;
  profile: ExposureProfile;
  progress: { status: ListingStatus; updated: string; followUp: string | null; note: string };
  overdue: boolean;
  onStatus: (s: ListingStatus) => void;
  onNote: (n: string) => void;
}) {
  const [open, setOpen] = useState(false);
  const search = broker.searchUrl?.({
    first: profile.first, last: profile.last, city: profile.city, state: profile.state,
  }) ?? null;

  return (
    <li className={`broker is-${progress.status}`}>
      <div className="broker__main">
        <div className="broker__id">
          <strong>{broker.name}</strong>
          <span className={`tag tag--${broker.sensitivity === "high" ? "warn" : "muted"}`}>
            {broker.sensitivity === "high" ? "High exposure" : broker.sensitivity === "medium" ? "Medium" : "Low"}
          </span>
          {overdue && <span className="tag tag--warn">Follow up</span>}
        </div>
        <p className="broker__publishes">{broker.publishes.join(" · ")}</p>
      </div>

      <div className="broker__links">
        <a className="btn" href={search ?? broker.site} target="_blank" rel="noreferrer noopener">
          {search ? "Find my listing" : "Search site"}
        </a>
        <a className="btn" href={broker.optOut} target="_blank" rel="noreferrer noopener">Opt out</a>
      </div>

      <div className="broker__status">
        <select value={progress.status} onChange={(e) => onStatus(e.target.value as ListingStatus)}>
          {STATUSES.map((s) => (
            <option key={s} value={s}>{STATUS_LABELS[s]}</option>
          ))}
        </select>
        <button className="linkish" onClick={() => setOpen((v) => !v)}>
          {open ? "Less" : "Details"}
        </button>
      </div>

      {open && (
        <div className="broker__detail">
          <dl className="kv">
            <div className="kv__row"><dt>Opt-out method</dt><dd>{methodLabel(broker.method)}</dd></div>
            <div className="kv__row"><dt>Turnaround</dt><dd>{broker.turnaround}</dd></div>
            <div className="kv__row"><dt>Notes</dt><dd>{broker.notes}</dd></div>
            {progress.updated && (
              <div className="kv__row"><dt>Status set</dt><dd>{progress.updated}</dd></div>
            )}
            {progress.followUp && (
              <div className="kv__row">
                <dt>Follow up after</dt>
                <dd>{progress.followUp}{overdue ? " — overdue" : ""}</dd>
              </div>
            )}
          </dl>
          <label className="field field--grow">
            <span className="field__label">Your note</span>
            <textarea
              rows={2}
              value={progress.note}
              onChange={(e) => onNote(e.target.value)}
              placeholder="Reference number, who you emailed, what they asked for…"
            />
          </label>
        </div>
      )}
    </li>
  );
}

function methodLabel(m: Broker["method"]): string {
  switch (m) {
    case "web-form": return "Web form";
    case "email": return "Email request";
    case "phone": return "Phone call";
    case "postal": return "Postal mail";
    case "account-required": return "Account or profile claim required";
  }
}

function Tile({ n, label, tone }: { n: number; label: string; tone: "ok" | "bad" | "warn" | "neutral" }) {
  return (
    <div className={`xtile xtile--${tone}`}>
      <strong>{n}</strong>
      <span>{label}</span>
    </div>
  );
}

function Field({ label, children }: { label: string; children: React.ReactNode }) {
  return (
    <label className="field field--grow">
      <span className="field__label">{label}</span>
      {children}
    </label>
  );
}
