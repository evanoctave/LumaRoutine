import { Link } from "react-router-dom";
import { ageOf } from "../lib/search";
import { fullName, initials, pluralize } from "../lib/format";
import type { SearchHit } from "../lib/types";

export default function PersonCard({ hit, rank }: { hit: SearchHit; rank: number }) {
  const { person, score, reasons } = hit;
  const current = person.addresses[0];
  const past = person.addresses.slice(1, 3);
  const relatives = person.relations.filter((r) => r.kind !== "Associate").length;

  return (
    <li className="pcard">
      <div className="pcard__rank">{rank}</div>
      <div className="pcard__avatar" aria-hidden="true">{initials(person)}</div>

      <div className="pcard__body">
        <div className="pcard__head">
          <h3 className="pcard__name">
            <Link to={`/report/${person.id}`}>{fullName(person)}</Link>
            {person.deceased && <span className="tag tag--muted">Deceased</span>}
          </h3>
          <Confidence score={score} />
        </div>

        <p className="pcard__meta">
          <span>Age {ageOf(person)}</span>
          {current && <span>{current.city}, {current.state}</span>}
          {person.aliases.length > 0 && (
            <span>Also known as {person.aliases.slice(0, 2).join(", ")}</span>
          )}
        </p>

        <dl className="pcard__facts">
          {current && (
            <div>
              <dt>Current address</dt>
              <dd>{current.line1}, {current.city}, {current.state} {current.zip}</dd>
            </div>
          )}
          {past.length > 0 && (
            <div>
              <dt>Previously</dt>
              <dd>{past.map((a) => `${a.city}, ${a.state}`).join(" · ")}</dd>
            </div>
          )}
          <div>
            <dt>On file</dt>
            <dd>
              {[
                pluralize(person.phones.length, "phone"),
                pluralize(person.emails.length, "email"),
                pluralize(relatives, "relative"),
                pluralize(person.court.length, "court record"),
              ].join(" · ")}
            </dd>
          </div>
        </dl>

        <ul className="pcard__reasons">
          {reasons.map((r, i) => (
            <li key={i}><strong>{r.field}:</strong> {r.detail}</li>
          ))}
        </ul>
      </div>

      <div className="pcard__action">
        <Link className="btn btn--primary" to={`/report/${person.id}`}>
          View report
        </Link>
      </div>
    </li>
  );
}

function Confidence({ score }: { score: number }) {
  const band = score >= 90 ? "high" : score >= 70 ? "mid" : "low";
  const label = band === "high" ? "Strong match" : band === "mid" ? "Likely match" : "Possible match";
  return (
    <span className={`conf conf--${band}`} title={`${score}% match confidence`}>
      <span className="conf__bar"><span style={{ width: `${score}%` }} /></span>
      {label} · {score}%
    </span>
  );
}
