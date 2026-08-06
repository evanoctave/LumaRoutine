import { useNavigate } from "react-router-dom";
import SearchForm from "../components/SearchForm";
import { emptyQuery, queryToParams, MODE_LABELS } from "../lib/query";
import { getRecent, clearRecent } from "../lib/storage";
import { datasetStats } from "../lib/dataset";
import { getExamples } from "../lib/examples";
import type { Query } from "../lib/types";
import { useState } from "react";

export default function Home() {
  const navigate = useNavigate();
  const stats = datasetStats();
  const examples = getExamples();
  const [recent, setRecent] = useState(getRecent());

  function go(q: Query) {
    navigate({ pathname: "/results", search: queryToParams(q).toString() });
  }

  return (
    <>
      <section className="hero">
        <h1>Find the person behind a name, number, or address.</h1>
        <p className="hero__sub">
          Veritrace pulls addresses, phone numbers, relatives, employment, licenses and court
          filings into one report — and shows you exactly why each result matched.
        </p>
        <SearchForm initial={emptyQuery("name")} onSubmit={go} />
        <div className="hero__examples">
          <span>Try:</span>
          {examples.map((ex) => (
            <button key={ex.label} className="chip" onClick={() => go(ex.query)}>
              {ex.label}
              <em>{ex.hint}</em>
            </button>
          ))}
        </div>
      </section>

      {recent.length > 0 && (
        <section className="panel">
          <div className="panel__head">
            <h2>Recent searches</h2>
            <button
              className="linkish"
              onClick={() => { clearRecent(); setRecent([]); }}
            >
              Clear
            </button>
          </div>
          <ul className="recents">
            {recent.map((r, i) => (
              <li key={i}>
                <button onClick={() => go(r.query)}>
                  <span className="recents__mode">{MODE_LABELS[r.query.mode]}</span>
                  <span className="recents__label">{r.label}</span>
                  <span className="recents__count">{r.hitCount} found</span>
                </button>
              </li>
            ))}
          </ul>
        </section>
      )}

      <section className="stats">
        <Stat n={stats.people.toLocaleString()} label="records indexed" />
        <Stat n={stats.addresses.toLocaleString()} label="address entries" />
        <Stat n={stats.phones.toLocaleString()} label="phone numbers" />
        <Stat n={stats.court.toLocaleString()} label="court filings" />
        <Stat n={String(stats.cities)} label="metro areas" />
      </section>

      <section className="features">
        <Feature
          title="Four ways in"
          body="Search by name with optional city, state and age range — or start from a phone number, an email address, or a street address and work backwards to the person."
        />
        <Feature
          title="Scored, explained matches"
          body="Every result carries a confidence score and a plain list of the fields that matched, including alias and nickname hits, so a weak match never looks like a certainty."
        />
        <Feature
          title="A connected graph"
          body="Relatives and associates link to their own reports, so you can walk a household or a set of former co-residents without starting a new search."
        />
        <Feature
          title="Yours to keep"
          body="Save a report, attach a note, and come back to it. Everything is stored in your browser — nothing is uploaded anywhere."
        />
      </section>
    </>
  );
}

function Stat({ n, label }: { n: string; label: string }) {
  return (
    <div className="stat">
      <strong>{n}</strong>
      <span>{label}</span>
    </div>
  );
}

function Feature({ title, body }: { title: string; body: string }) {
  return (
    <article className="feature">
      <h3>{title}</h3>
      <p>{body}</p>
    </article>
  );
}
