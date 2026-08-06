import { useEffect, useState } from "react";
import { Link, useParams } from "react-router-dom";
import { getPerson } from "../lib/dataset";
import { ageOf } from "../lib/search";
import {
  bornLabel, fullName, initials, money, pluralize, spanLabel, ymLong, ymShort,
} from "../lib/format";
import { getSaved, isSaved, saveReport, setNote, unsaveReport } from "../lib/storage";
import type { CourtRecord, Person, Relation } from "../lib/types";
import NotFound from "./NotFound";

const SECTIONS = [
  { id: "identity", label: "Identity" },
  { id: "contact", label: "Contact" },
  { id: "addresses", label: "Address history" },
  { id: "relatives", label: "Relatives & associates" },
  { id: "work", label: "Work & education" },
  { id: "court", label: "Court records" },
  { id: "financial", label: "Financial" },
  { id: "licenses", label: "Licenses" },
  { id: "web", label: "Web presence" },
];

export default function Report() {
  const { id } = useParams();
  const person = id ? getPerson(id) : undefined;
  const [saved, setSaved] = useState(false);
  const [note, setNoteText] = useState("");
  const [noteOpen, setNoteOpen] = useState(false);

  useEffect(() => {
    if (!person) return;
    setSaved(isSaved(person.id));
    setNoteText(getSaved().find((s) => s.personId === person.id)?.note ?? "");
    setNoteOpen(false);
    window.scrollTo(0, 0);
  }, [person?.id]);

  if (!person) return <NotFound />;

  const current = person.addresses[0];
  const relatives = person.relations.filter((r) => r.kind !== "Associate");
  const associates = person.relations.filter((r) => r.kind === "Associate");
  const criminal = person.court.filter((c) => c.kind === "Criminal");
  const traffic = person.court.filter((c) => c.kind === "Traffic");
  const civil = person.court.filter((c) => c.kind === "Civil");

  function toggleSave() {
    if (!person) return;
    if (saved) {
      unsaveReport(person.id);
      setSaved(false);
    } else {
      saveReport({
        personId: person.id,
        name: fullName(person),
        location: current ? `${current.city}, ${current.state}` : "Unknown",
      });
      setSaved(true);
    }
  }

  function commitNote(next: string) {
    setNoteText(next);
    if (!person) return;
    if (!isSaved(person.id)) {
      saveReport({
        personId: person.id,
        name: fullName(person),
        location: current ? `${current.city}, ${current.state}` : "Unknown",
        note: next,
      });
      setSaved(true);
    } else {
      setNote(person.id, next);
    }
  }

  return (
    <article className="report">
      <p className="crumb"><Link to="/">Search</Link> / Report</p>

      <header className="rhead">
        <div className="rhead__avatar" aria-hidden="true">{initials(person)}</div>
        <div className="rhead__main">
          <h1>
            {fullName(person)}
            {person.deceased && <span className="tag tag--muted">Deceased</span>}
          </h1>
          <p className="rhead__meta">
            <span>Age {ageOf(person)}</span>
            <span>Born {bornLabel(person)}</span>
            {current && <span>{current.city}, {current.state}</span>}
          </p>
          {person.aliases.length > 0 && (
            <p className="rhead__aka">Also known as {person.aliases.join(" · ")}</p>
          )}
        </div>
        <div className="rhead__actions">
          <button className={`btn ${saved ? "" : "btn--primary"}`} onClick={toggleSave}>
            {saved ? "Saved ✓" : "Save report"}
          </button>
          <button className="btn" onClick={() => setNoteOpen((v) => !v)}>
            {note ? "Edit note" : "Add note"}
          </button>
          <button className="btn" onClick={() => window.print()}>Print</button>
        </div>
      </header>

      {noteOpen && (
        <div className="notebox">
          <label className="field field--grow">
            <span className="field__label">Your note (stored in this browser only)</span>
            <textarea
              rows={3}
              value={note}
              onChange={(e) => commitNote(e.target.value)}
              placeholder="Why you're looking at this record…"
            />
          </label>
        </div>
      )}

      <ul className="summary">
        <SummaryStat n={person.addresses.length} label="addresses" />
        <SummaryStat n={person.phones.length} label="phones" />
        <SummaryStat n={person.emails.length} label="emails" />
        <SummaryStat n={relatives.length} label="relatives" />
        <SummaryStat n={criminal.length} label="criminal records" flag={criminal.length > 0} />
        <SummaryStat n={person.financial.length} label="financial filings" />
      </ul>

      <nav className="secnav">
        {SECTIONS.map((s) => (
          <a key={s.id} href={`#${s.id}`}>{s.label}</a>
        ))}
      </nav>

      <Section id="identity" title="Identity">
        <dl className="kv">
          <Row label="Full name" value={fullName(person)} />
          <Row label="First / middle / last"
               value={[person.first, person.middle ?? "—", person.last].join(" / ")} />
          {person.suffix && <Row label="Suffix" value={person.suffix} />}
          <Row label="Age" value={String(ageOf(person))} />
          <Row label="Date of birth" value={`${bornLabel(person)} (month precision)`} />
          <Row label="Aliases" value={person.aliases.length ? person.aliases.join(", ") : "None on file"} />
          <Row label="Status" value={person.deceased ? "Deceased" : "Living"} />
          <Row label="Record id" value={person.id} mono />
        </dl>
      </Section>

      <Section id="contact" title="Contact information"
               note="Numbers use the reserved 555-01xx fictional range.">
        {person.phones.length === 0 && person.emails.length === 0 ? (
          <Empty>No contact records on file.</Empty>
        ) : (
          <>
            {person.phones.length > 0 && (
              <table className="table">
                <thead>
                  <tr><th>Phone</th><th>Type</th><th>Carrier</th><th>Last reported</th></tr>
                </thead>
                <tbody>
                  {person.phones.map((ph) => (
                    <tr key={ph.number}>
                      <td className="mono">
                        {ph.number}
                        {ph.primary && <span className="tag">Primary</span>}
                      </td>
                      <td>{ph.type}</td>
                      <td>{ph.carrier}</td>
                      <td>{ymShort(ph.lastReported)}</td>
                    </tr>
                  ))}
                </tbody>
              </table>
            )}
            {person.emails.length > 0 && (
              <table className="table">
                <thead>
                  <tr><th>Email</th><th>Last reported</th><th>Exposure</th></tr>
                </thead>
                <tbody>
                  {person.emails.map((em) => (
                    <tr key={em.address}>
                      <td className="mono">{em.address}</td>
                      <td>{ymShort(em.lastReported)}</td>
                      <td>
                        {em.breached
                          ? <span className="tag tag--warn">In a credential dump</span>
                          : <span className="muted">Not seen in a dump</span>}
                      </td>
                    </tr>
                  ))}
                </tbody>
              </table>
            )}
          </>
        )}
      </Section>

      <Section id="addresses" title="Address history">
        <ol className="timeline">
          {person.addresses.map((a, i) => (
            <li key={`${a.line1}-${a.from}`} className={i === 0 ? "is-current" : ""}>
              <div className="timeline__when">
                {ymShort(a.from)} – {a.to ? ymShort(a.to) : "Present"}
                <em>{spanLabel(a.from, a.to)}</em>
              </div>
              <div className="timeline__what">
                <strong>{a.line1}</strong>
                <span>{a.city}, {a.state} {a.zip}</span>
                <span className="muted">{a.county} County</span>
                {i === 0 && <span className="tag">Current</span>}
              </div>
            </li>
          ))}
        </ol>
      </Section>

      <Section id="relatives" title="Relatives & associates">
        {relatives.length === 0 && associates.length === 0 ? (
          <Empty>No linked people on file.</Empty>
        ) : (
          <>
            {relatives.length > 0 && (
              <>
                <h4 className="subhead">{pluralize(relatives.length, "relative")}</h4>
                <ul className="people">
                  {relatives.map((r) => <RelationLink key={r.personId} relation={r} />)}
                </ul>
              </>
            )}
            {associates.length > 0 && (
              <>
                <h4 className="subhead">Possible associates</h4>
                <p className="hint">
                  Weaker links — shared addresses, overlapping records. Treat with suspicion.
                </p>
                <ul className="people">
                  {associates.map((r) => <RelationLink key={r.personId} relation={r} />)}
                </ul>
              </>
            )}
          </>
        )}
      </Section>

      <Section id="work" title="Work & education">
        {person.jobs.length === 0 && person.schools.length === 0 ? (
          <Empty>No employment or education records on file.</Empty>
        ) : (
          <>
            {person.jobs.length > 0 && (
              <ol className="timeline">
                {person.jobs.map((j, i) => (
                  <li key={i} className={j.to === null ? "is-current" : ""}>
                    <div className="timeline__when">
                      {ymShort(j.from)} – {j.to ? ymShort(j.to) : "Present"}
                    </div>
                    <div className="timeline__what">
                      <strong>{j.title}</strong>
                      <span>{j.employer}</span>
                    </div>
                  </li>
                ))}
              </ol>
            )}
            {person.schools.length > 0 && (
              <table className="table">
                <thead><tr><th>School</th><th>Type</th><th>Class of</th></tr></thead>
                <tbody>
                  {person.schools.map((s, i) => (
                    <tr key={i}><td>{s.name}</td><td>{s.kind}</td><td>{s.gradYear}</td></tr>
                  ))}
                </tbody>
              </table>
            )}
          </>
        )}
      </Section>

      <Section
        id="court"
        title="Court records"
        note="Dispositions matter more than charges. A filing is not a conviction."
      >
        {person.court.length === 0 ? (
          <Empty>No court records on file.</Empty>
        ) : (
          <>
            {criminal.length > 0 && <CourtTable title="Criminal" rows={criminal} />}
            {traffic.length > 0 && <CourtTable title="Traffic" rows={traffic} />}
            {civil.length > 0 && <CourtTable title="Civil" rows={civil} />}
          </>
        )}
      </Section>

      <Section id="financial" title="Financial filings">
        {person.financial.length === 0 ? (
          <Empty>No bankruptcies, liens or judgments on file.</Empty>
        ) : (
          <table className="table">
            <thead>
              <tr><th>Type</th><th>Case</th><th>Filed</th><th>Jurisdiction</th><th>Amount</th><th>Status</th></tr>
            </thead>
            <tbody>
              {person.financial.map((f) => (
                <tr key={f.id}>
                  <td>{f.kind}</td>
                  <td className="mono">{f.caseNumber}</td>
                  <td>{ymShort(f.filed)}</td>
                  <td>{f.jurisdiction}</td>
                  <td>{money(f.amount)}</td>
                  <td><span className="tag">{f.status}</span></td>
                </tr>
              ))}
            </tbody>
          </table>
        )}
      </Section>

      <Section id="licenses" title="Licenses & permits">
        {person.licenses.length === 0 ? (
          <Empty>No professional licenses on file.</Empty>
        ) : (
          <table className="table">
            <thead><tr><th>License</th><th>Number</th><th>State</th><th>Issued</th><th>Status</th></tr></thead>
            <tbody>
              {person.licenses.map((l, i) => (
                <tr key={i}>
                  <td>{l.kind}</td>
                  <td className="mono">{l.number}</td>
                  <td>{l.state}</td>
                  <td>{ymLong(l.issued)}</td>
                  <td>
                    <span className={`tag ${l.status === "Active" ? "tag--ok" : "tag--muted"}`}>
                      {l.status}
                    </span>
                  </td>
                </tr>
              ))}
            </tbody>
          </table>
        )}
      </Section>

      <Section id="web" title="Web presence">
        {person.profiles.length === 0 ? (
          <Empty>No linked profiles on file.</Empty>
        ) : (
          <ul className="profiles">
            {person.profiles.map((p, i) => (
              <li key={i}>
                <span className="profiles__net">{p.network}</span>
                <span className="mono">{p.url}</span>
                <span className="muted">@{p.handle}</span>
              </li>
            ))}
          </ul>
        )}
      </Section>

      <p className="report__foot">
        Synthesized record · generated locally · not a consumer report and not about a real person.
      </p>
    </article>
  );
}

function RelationLink({ relation }: { relation: Relation }) {
  const other: Person | undefined = getPerson(relation.personId);
  if (!other) return null;
  const addr = other.addresses[0];
  return (
    <li>
      <Link to={`/report/${other.id}`}>
        <span className="people__avatar" aria-hidden="true">{initials(other)}</span>
        <span className="people__body">
          <strong>{fullName(other)}</strong>
          <span className="muted">
            {relation.kind} · Age {ageOf(other)}
            {addr ? ` · ${addr.city}, ${addr.state}` : ""}
          </span>
        </span>
      </Link>
    </li>
  );
}

function CourtTable({ title, rows }: { title: string; rows: CourtRecord[] }) {
  return (
    <>
      <h4 className="subhead">{title}</h4>
      <table className="table">
        <thead>
          <tr><th>Filed</th><th>Charge</th><th>Class</th><th>Case</th><th>Disposition</th><th>Sentence</th></tr>
        </thead>
        <tbody>
          {rows.map((c) => (
            <tr key={c.id}>
              <td>{ymShort(c.filed)}</td>
              <td>
                {c.charge}
                <span className="muted block">{c.jurisdiction}</span>
              </td>
              <td>{c.category}</td>
              <td className="mono">{c.caseNumber}</td>
              <td>
                <span className={`tag ${dispositionClass(c.disposition)}`}>{c.disposition}</span>
              </td>
              <td>{c.sentence ?? "—"}</td>
            </tr>
          ))}
        </tbody>
      </table>
    </>
  );
}

function dispositionClass(d: CourtRecord["disposition"]): string {
  if (d === "Dismissed" || d === "Acquitted") return "tag--ok";
  if (d === "Pending") return "tag--muted";
  return "tag--warn";
}

function Section({
  id, title, note, children,
}: {
  id: string; title: string; note?: string; children: React.ReactNode;
}) {
  return (
    <section className="rsection" id={id}>
      <h2>{title}</h2>
      {note && <p className="hint">{note}</p>}
      {children}
    </section>
  );
}

function Row({ label, value, mono }: { label: string; value: string; mono?: boolean }) {
  return (
    <div className="kv__row">
      <dt>{label}</dt>
      <dd className={mono ? "mono" : undefined}>{value}</dd>
    </div>
  );
}

function SummaryStat({ n, label, flag }: { n: number; label: string; flag?: boolean }) {
  return (
    <li className={flag ? "is-flagged" : undefined}>
      <strong>{n}</strong>
      <span>{label}</span>
    </li>
  );
}

function Empty({ children }: { children: React.ReactNode }) {
  return <p className="muted empty-line">{children}</p>;
}
