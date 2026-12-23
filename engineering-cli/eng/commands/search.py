"""``eng search`` - full-text search."""
from __future__ import annotations

from eng.core import search
from eng.ui import Context


def register(subparsers) -> None:
    p = subparsers.add_parser("search", help="full-text search over chapters, notes, questions, cards and docs",
                              description="All words must match; quote a phrase inside the query to keep it together. "
                                          "Solutions and hints are never searched.")
    p.add_argument("query", nargs="+", metavar="QUERY")
    p.add_argument("-k", "--kind", action="append", choices=search.SEARCH_KINDS, help="only this kind (repeatable)")
    p.add_argument("-d", "--domain", help="only this domain, e.g. embedded")
    p.add_argument("-n", "--limit", type=int, default=15, help="maximum results (default 15)")
    p.add_argument("--json", action="store_true", help="machine-readable output")
    p.set_defaults(func=run)


def run(args, ctx: Context) -> int:
    query = " ".join(args.query)
    hits = search.search(ctx.app, query, args.kind, args.domain, args.limit)
    if args.json:
        ctx.emit_json([h.to_dict() for h in hits])
        return 0 if hits else 1
    for hit in hits:
        ctx.print(f"{ctx.style(hit.title, 'bold')}  {ctx.style(f'[{hit.kind}] {hit.item_id}', 'cyan')}")
        ctx.print(f"    {hit.snippet}")
        ctx.print(f"    {hit.path}", "dim")
    if not hits:
        ctx.print(f"Nothing found for '{query}'.")
    return 0 if hits else 1
