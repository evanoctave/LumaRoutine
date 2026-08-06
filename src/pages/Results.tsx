import { useEffect, useMemo, useState } from "react";
import { useNavigate, useSearchParams, Link } from "react-router-dom";
import SearchForm from "../components/SearchForm";
import PersonCard from "../components/PersonCard";
import { paramsToQuery, queryToParams, describeQuery, MODE_LABELS } from "../lib/query";
import { runSearch, isQueryEmpty, ageOf } from "../lib/search";
import { pushRecent } from "../lib/storage";
import type { Query } from "../lib/types";

const PAGE_SIZE = 10;
type Sort = "score" | "age-asc" | "age-desc" | "name" | "city";

export default function Results() {
  const [params, setParams] = useSearchParams();
  const navigate = useNavigate();
  const query = useMemo(() => paramsToQuery(params), [params]);
  const [sort, setSort] = useState<Sort>("score");
  const [page, setPage] = useState(1);
  const [editing, setEditing] = useState(false);

  const hits = useMemo(() => (isQueryEmpty(query) ? [] : runSearch(query)), [query]);
  const label = describeQuery(query);

  // Reset paging whenever the query itself changes.
  useEffect(() => { setPage(1); }, [params.toString()]);

  useEffect(() => {
    if (!isQueryEmpty(query)) {
      pushRecent({ query, label, hitCount: hits.length });
    }
  }, [params.toString()]);

  const sorted = useMemo(() => {
    const copy = [...hits];
    switch (sort) {
      case "age-asc": return copy.sort((a, b) => ageOf(a.person) - ageOf(b.person));
      case "age-desc": return copy.sort((a, b) => ageOf(b.person) - ageOf(a.person));
      case "name":
        return copy.sort((a, b) =>
          `${a.person.last} ${a.person.first}`.localeCompare(`${b.person.last} ${b.person.first}`));
      case "city":
        return copy.sort((a, b) =>
          (a.person.addresses[0]?.city ?? "").localeCompare(b.person.addresses[0]?.city ?? ""));
      default: return copy;
    }
  }, [hits, sort]);

  const pageCount = Math.max(1, Math.ceil(sorted.length / PAGE_SIZE));
  const clamped = Math.min(page, pageCount);
  const shown = sorted.slice((clamped - 1) * PAGE_SIZE, clamped * PAGE_SIZE);

  function research(q: Query) {
    setParams(queryToParams(q));
    setEditing(false);
  }

  return (
    <>
      <div className="results__bar">
        <div>
          <p className="crumb">
            <Link to="/">Search</Link> / {MODE_LABELS[query.mode]}
          </p>
          <h1 className="results__title">{label}</h1>
          <p className="results__count">
            {isQueryEmpty(query)
              ? "Enter something to search."
              : `${sorted.length} ${sorted.length === 1 ? "record" : "records"} matched`}
          </p>
        </div>
        <div className="results__tools">
          <label className="field field--inline">
            <span className="field__label">Sort</span>
            <select value={sort} onChange={(e) => setSort(e.target.value as Sort)}>
              <option value="score">Best match</option>
              <option value="name">Last name</option>
              <option value="city">City</option>
              <option value="age-asc">Age, youngest</option>
              <option value="age-desc">Age, oldest</option>
            </select>
          </label>
          <button className="btn" onClick={() => setEditing((v) => !v)}>
            {editing ? "Close" : "Edit search"}
          </button>
        </div>
      </div>

      {editing && (
        <div className="panel">
          <SearchForm initial={query} onSubmit={research} variant="compact" />
        </div>
      )}

      {sorted.length === 0 ? (
        <EmptyState query={query} onReset={() => navigate("/")} />
      ) : (
        <>
          <ol className="plist">
            {shown.map((hit, i) => (
              <PersonCard
                key={hit.person.id}
                hit={hit}
                rank={(clamped - 1) * PAGE_SIZE + i + 1}
              />
            ))}
          </ol>

          {pageCount > 1 && (
            <nav className="pager">
              <button
                className="btn"
                disabled={clamped === 1}
                onClick={() => setPage(clamped - 1)}
              >
                Previous
              </button>
              <span>Page {clamped} of {pageCount}</span>
              <button
                className="btn"
                disabled={clamped === pageCount}
                onClick={() => setPage(clamped + 1)}
              >
                Next
              </button>
            </nav>
          )}
        </>
      )}
    </>
  );
}

function EmptyState({ query, onReset }: { query: Query; onReset: () => void }) {
  const tips: string[] = [];
  if (query.mode === "name") {
    if (query.city || query.state) tips.push("Drop the city or state — the person may have moved.");
    if (query.ageMin || query.ageMax) tips.push("Widen the age range.");
    if (query.first && query.last) tips.push("Try the last name on its own.");
    tips.push("Check the spelling; close misspellings still match, but only by a letter or two.");
  }
  if (query.mode === "phone") tips.push("Try just the last seven digits.");
  if (query.mode === "email") tips.push("Try the part before the @, which matches as a fragment.");
  if (query.mode === "address") tips.push("Try the city alone, without the street.");

  return (
    <div className="empty">
      <h2>No records matched.</h2>
      <ul>{tips.map((t, i) => <li key={i}>{t}</li>)}</ul>
      <button className="btn btn--primary" onClick={onReset}>Start a new search</button>
    </div>
  );
}
