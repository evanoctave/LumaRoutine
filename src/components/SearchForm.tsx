import { useState } from "react";
import { CITIES } from "../lib/vocab";
import { MODE_LABELS, emptyQuery } from "../lib/query";
import { isQueryEmpty } from "../lib/search";
import type { Query, SearchMode } from "../lib/types";

const STATES = Array.from(new Set(CITIES.map((c) => c.state))).sort();
const MODES: SearchMode[] = ["name", "phone", "email", "address"];

interface Props {
  initial: Query;
  onSubmit: (q: Query) => void;
  variant?: "hero" | "compact";
}

export default function SearchForm({ initial, onSubmit, variant = "hero" }: Props) {
  const [query, setQuery] = useState<Query>(initial);
  const [showFilters, setShowFilters] = useState(
    initial.mode === "name" && Boolean(initial.ageMin || initial.ageMax),
  );

  function switchMode(mode: SearchMode) {
    if (mode === query.mode) return;
    setQuery(emptyQuery(mode));
  }

  function update<K extends string>(key: K, value: string) {
    setQuery((prev) => ({ ...prev, [key]: value }) as Query);
  }

  function submit(e: React.FormEvent) {
    e.preventDefault();
    if (!isQueryEmpty(query)) onSubmit(query);
  }

  const disabled = isQueryEmpty(query);

  return (
    <form className={`search search--${variant}`} onSubmit={submit}>
      <div className="search__tabs" role="tablist">
        {MODES.map((m) => (
          <button
            key={m}
            type="button"
            role="tab"
            aria-selected={query.mode === m}
            className={`search__tab ${query.mode === m ? "is-active" : ""}`}
            onClick={() => switchMode(m)}
          >
            {MODE_LABELS[m]}
          </button>
        ))}
      </div>

      <div className="search__fields">
        {query.mode === "name" && (
          <>
            <Field label="First name" grow>
              <input
                autoFocus={variant === "hero"}
                value={query.first}
                onChange={(e) => update("first", e.target.value)}
                placeholder="Jennifer"
              />
            </Field>
            <Field label="Last name" grow>
              <input
                value={query.last}
                onChange={(e) => update("last", e.target.value)}
                placeholder="Alvarez"
              />
            </Field>
            <Field label="City">
              <input
                value={query.city}
                onChange={(e) => update("city", e.target.value)}
                placeholder="Optional"
              />
            </Field>
            <Field label="State">
              <select value={query.state} onChange={(e) => update("state", e.target.value)}>
                <option value="">Any</option>
                {STATES.map((s) => (
                  <option key={s} value={s}>{s}</option>
                ))}
              </select>
            </Field>
          </>
        )}

        {query.mode === "phone" && (
          <Field label="Phone number" grow>
            <input
              autoFocus={variant === "hero"}
              value={query.phone}
              onChange={(e) => update("phone", e.target.value)}
              placeholder="(602) 555-0114"
              inputMode="tel"
            />
          </Field>
        )}

        {query.mode === "email" && (
          <Field label="Email address" grow>
            <input
              autoFocus={variant === "hero"}
              value={query.email}
              onChange={(e) => update("email", e.target.value)}
              placeholder="name@mailhaven.com"
              inputMode="email"
            />
          </Field>
        )}

        {query.mode === "address" && (
          <>
            <Field label="Street address" grow>
              <input
                autoFocus={variant === "hero"}
                value={query.line1}
                onChange={(e) => update("line1", e.target.value)}
                placeholder="4120 Cedar Ave"
              />
            </Field>
            <Field label="City" grow>
              <input
                value={query.city}
                onChange={(e) => update("city", e.target.value)}
                placeholder="Denver"
              />
            </Field>
            <Field label="State">
              <select value={query.state} onChange={(e) => update("state", e.target.value)}>
                <option value="">Any</option>
                {STATES.map((s) => (
                  <option key={s} value={s}>{s}</option>
                ))}
              </select>
            </Field>
          </>
        )}

        <button className="btn btn--primary search__go" type="submit" disabled={disabled}>
          Search
        </button>
      </div>

      {query.mode === "name" && (
        <div className="search__extra">
          <button
            type="button"
            className="linkish"
            onClick={() => setShowFilters((v) => !v)}
            aria-expanded={showFilters}
          >
            {showFilters ? "Hide age filter" : "Narrow by age"}
          </button>
          {showFilters && (
            <div className="search__ages">
              <label>
                Age from
                <input
                  type="number"
                  min={0}
                  max={120}
                  value={query.ageMin}
                  onChange={(e) => update("ageMin", e.target.value)}
                />
              </label>
              <label>
                to
                <input
                  type="number"
                  min={0}
                  max={120}
                  value={query.ageMax}
                  onChange={(e) => update("ageMax", e.target.value)}
                />
              </label>
            </div>
          )}
        </div>
      )}
    </form>
  );
}

function Field({
  label,
  children,
  grow,
}: {
  label: string;
  children: React.ReactNode;
  grow?: boolean;
}) {
  return (
    <label className={`field ${grow ? "field--grow" : ""}`}>
      <span className="field__label">{label}</span>
      {children}
    </label>
  );
}
