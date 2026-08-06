import { useState } from "react";
import { Link } from "react-router-dom";
import { getSaved, unsaveReport, setNote } from "../lib/storage";
import { getPerson } from "../lib/dataset";
import { initials } from "../lib/format";

export default function Saved() {
  const [items, setItems] = useState(getSaved());

  function drop(id: string) {
    unsaveReport(id);
    setItems(getSaved());
  }

  function editNote(id: string, text: string) {
    setNote(id, text);
    setItems((prev) => prev.map((s) => (s.personId === id ? { ...s, note: text } : s)));
  }

  if (items.length === 0) {
    return (
      <div className="empty">
        <h1>No saved reports yet.</h1>
        <p>Open any report and hit <strong>Save report</strong> to keep it here.</p>
        <Link className="btn btn--primary" to="/">Start searching</Link>
      </div>
    );
  }

  return (
    <>
      <h1 className="page-title">Saved reports</h1>
      <p className="hint">
        Stored in this browser's local storage. Clearing site data removes them.
      </p>
      <ul className="saved">
        {items.map((s) => {
          const person = getPerson(s.personId);
          return (
            <li key={s.personId}>
              <div className="saved__avatar" aria-hidden="true">
                {person ? initials(person) : "?"}
              </div>
              <div className="saved__body">
                <h3><Link to={`/report/${s.personId}`}>{s.name}</Link></h3>
                <p className="muted">
                  {s.location} · saved {new Date(s.savedAt).toLocaleDateString()}
                </p>
                <label className="field field--grow">
                  <span className="field__label">Note</span>
                  <textarea
                    rows={2}
                    value={s.note}
                    placeholder="Add a note…"
                    onChange={(e) => editNote(s.personId, e.target.value)}
                  />
                </label>
              </div>
              <button className="btn" onClick={() => drop(s.personId)}>Remove</button>
            </li>
          );
        })}
      </ul>
    </>
  );
}
