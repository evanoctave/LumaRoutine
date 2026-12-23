"""Full-text search over the content index.

Uses SQLite FTS5 (BM25 ranking, title weighted over headings over body) when the SQLite build
has it, and a plain ``LIKE`` scan with a simple score otherwise - same function, same result
type, so callers never care which one ran. Solutions and hint files are never in the index
(see :mod:`eng.core.content_parse`), so search cannot spoil an exercise.
"""
from __future__ import annotations

import re
import sqlite3
from dataclasses import dataclass
from typing import Any, Sequence

from . import content
from .app import App

#: Kinds a search row can have (``--kind`` accepts these).
SEARCH_KINDS = ("chapter", "note", "doc", "library", "question", "card", "interview",
                "challenge", "lab", "assessment", "template")
_TOKEN_RE = re.compile(r'"([^"]+)"|(\S+)')
_WORD_RE = re.compile(r"\w+", re.UNICODE)


@dataclass(frozen=True)
class SearchHit:
    doc_id: str          # unique row id; "<quiz id>#<question id>" for questions and cards
    item_id: str         # the indexed item the text belongs to
    kind: str
    title: str
    path: str
    domain: str | None
    snippet: str         # matched text with [brackets] around the matching terms
    score: float         # larger is better

    def to_dict(self) -> dict[str, Any]:
        return {"doc_id": self.doc_id, "item_id": self.item_id, "kind": self.kind,
                "title": self.title, "path": self.path, "domain": self.domain,
                "snippet": self.snippet, "score": round(self.score, 4)}


def query_terms(query: str) -> list[str]:
    """Split a user query into terms; ``"quoted phrases"`` stay together."""
    terms: list[str] = []
    for phrase, word in _TOKEN_RE.findall(query):
        text = " ".join(_WORD_RE.findall(phrase or word))
        if text:
            terms.append(text)
    return terms


def fts_query(query: str) -> str:
    """Build a safe FTS5 expression: every term is quoted (so user punctuation can never be
    FTS syntax), all terms must match, and the last term matches as a prefix (search-as-you-type)."""
    terms = query_terms(query)
    if not terms:
        return ""
    quoted = ['"' + term.replace('"', '""') + '"' for term in terms]
    if not query.rstrip().endswith('"'):
        quoted[-1] += "*"
    return " ".join(quoted)


def _clean(text: str) -> str:
    return " ".join(text.split())


def _filters(kinds: Sequence[str] | None, domain: str | None) -> tuple[str, list[Any]]:
    sql, params = "", []
    if kinds:
        sql += f" AND idx_search.kind IN ({', '.join('?' for _ in kinds)})"
        params.extend(kinds)
    if domain:
        sql += " AND i.domain = ?"
        params.append(domain)
    return sql, params


def _search_fts(app: App, query: str, kinds: Sequence[str] | None, domain: str | None,
                limit: int) -> list[SearchHit]:
    expression = fts_query(query)
    if not expression:
        return []
    extra, params = _filters(kinds, domain)
    rows = app.conn.execute(
        "SELECT idx_search.doc_id, idx_search.item_id, idx_search.kind, idx_search.path, idx_search.title, "
        "i.domain AS domain, snippet(idx_search, -1, '[', ']', ' … ', 16) AS snip, "
        "bm25(idx_search, 0.0, 0.0, 0.0, 0.0, 8.0, 4.0, 1.0) AS rank "
        "FROM idx_search LEFT JOIN idx_items i ON i.id = idx_search.item_id "
        f"WHERE idx_search MATCH ?{extra} ORDER BY rank LIMIT ?", (expression, *params, limit)).fetchall()
    return [SearchHit(r["doc_id"], r["item_id"], r["kind"], r["title"], r["path"], r["domain"],
                      _clean(r["snip"] or ""), -float(r["rank"])) for r in rows]


def _like_snippet(text: str, terms: list[str], width: int = 70) -> str:
    lowered = text.lower()
    position = min((p for p in (lowered.find(t) for t in terms) if p >= 0), default=-1)
    if position < 0:
        return _clean(text[: 2 * width])
    start = max(0, position - width)
    piece = text[start: position + width]
    for term in terms:
        piece = re.sub(re.escape(term), lambda m: f"[{m.group(0)}]", piece, flags=re.IGNORECASE)
    return ("… " if start else "") + _clean(piece) + (" …" if position + width < len(text) else "")


def _search_like(app: App, query: str, kinds: Sequence[str] | None, domain: str | None,
                 limit: int) -> list[SearchHit]:
    terms = [t.lower() for t in query_terms(query)]
    if not terms:
        return []
    extra, params = _filters(kinds, domain)
    where, like_params = [], []
    for term in terms:
        pattern = "%" + term.replace("\\", "\\\\").replace("%", "\\%").replace("_", "\\_") + "%"
        where.append("(lower(idx_search.title) LIKE ? ESCAPE '\\' OR lower(idx_search.headings) LIKE ? "
                     "ESCAPE '\\' OR lower(idx_search.body) LIKE ? ESCAPE '\\')")
        like_params.extend([pattern] * 3)
    rows = app.conn.execute(
        "SELECT idx_search.doc_id, idx_search.item_id, idx_search.kind, idx_search.path, idx_search.title, "
        "idx_search.headings, idx_search.body, i.domain AS domain "
        "FROM idx_search LEFT JOIN idx_items i ON i.id = idx_search.item_id "
        f"WHERE {' AND '.join(where)}{extra}", (*like_params, *params)).fetchall()
    hits = []
    for r in rows:
        title, heads, body = (r["title"] or "").lower(), (r["headings"] or "").lower(), (r["body"] or "").lower()
        score = sum(8.0 * (t in title) + 4.0 * (t in heads) + min(body.count(t), 5) for t in terms)
        source = r["body"] if any(t in body for t in terms) else (r["headings"] or r["title"])
        hits.append(SearchHit(r["doc_id"], r["item_id"], r["kind"], r["title"], r["path"], r["domain"],
                              _like_snippet(source or "", terms), score))
    hits.sort(key=lambda h: (-h.score, h.path, h.doc_id))
    return hits[:limit]


def search(app: App, query: str, kinds: Sequence[str] | None = None, domain: str | None = None,
           limit: int = 20) -> list[SearchHit]:
    """Search titles, headings and body text of all indexed Markdown plus quiz-question,
    flashcard and interview-question text. All terms must match; best matches first.

    ``kinds`` filters on :data:`SEARCH_KINDS`; ``domain`` on the owning item's domain (a quiz
    question inherits the domain of its chapter).
    """
    content.ensure_index(app)
    limit = max(1, int(limit))
    if content.search_mode(app.conn) == "fts5":
        try:
            return _search_fts(app, query, kinds, domain, limit)
        except sqlite3.OperationalError:
            pass  # an expression FTS5 still rejects: degrade to the scan instead of failing
    return _search_like(app, query, kinds, domain, limit)
