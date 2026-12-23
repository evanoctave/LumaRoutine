---
id: doc-knowledge-base
title: Knowledge Base
type: doc
domain: meta
tags: [knowledge-base, obsidian, tooling]
updated: 2026-12-23
---

# Knowledge Base

## Purpose

The lookup layer of Engineering OS: one concept per short note, for the moment you need the
definition, the formula, the command or the pitfall and not a whole chapter. The textbook teaches;
the knowledge base reminds. It is plain Markdown and works offline with no service of any kind.

## What is here

| Path | Contents |
|---|---|
| `00-maps/` | Maps of Content: `HOME.md` and one `moc-*.md` per discipline. Start here. |
| `c/` `cpp/` `architecture/` `toolchain/` `embedded/` `protocols/` `rtos/` | Concept notes |
| `electronics/` `digital/` `linux/` `networking/` `debugging/` `security/` `robotics/` `math/` | Concept notes |
| `patterns/` `principles/` | Design patterns and engineering principles |
| `reference-sheets/` | Dense one-page sheets (`sheet-*.md`) |
| `procedures/` | Step-by-step debugging and bring-up procedures |
| `snippets/` | Short reusable code (`snippet-*.md`) |
| `glossary/` | Glossaries per domain |
| `projects/` `academic/` | Project knowledge and course-note scaffolds |
| `scripts/` | `validate_links.py`, `build_index.py`, `find_duplicates.py`, shared `vaultlib.py`, tests |
| `_meta/` | `vault-manifest.yaml` (planned notes), `templates/`, generated `index.json` and `chunks.jsonl` |
| [`INDEX.md`](INDEX.md) | Generated table of every note, and the planned notes still missing |

A folder exists only once it holds a note.

## How to use it

### In Obsidian

Choose **Open folder as vault** and select this `knowledge-base/` folder (not the repository root,
so that file names resolve as intended). Open `00-maps/HOME.md`. The quick switcher finds notes by
file name or alias; the backlinks pane shows what refers to the current note. To use the templates,
enable the **Templates** core plugin; `.obsidian/templates.json` already points it at
`_meta/templates/`. The other settings there make new links wikilinks and hide `scripts/` from search.
Links that leave the vault (to textbook chapters and labs) do not open inside Obsidian; follow them
in a text editor or on GitHub.

### Without Obsidian

Every note is a readable text file. Start at [INDEX.md](INDEX.md), which uses ordinary Markdown
links. A wikilink `[[name]]` or `[[name|label]]` means the file `name.md` somewhere under this folder:

```bash
# run from knowledge-base/
find . -name 'volatile-keyword.md'          # follow [[volatile-keyword]]
grep -rli 'priority inversion' --include='*.md' .
grep -rl '\[\[volatile-keyword' .              # what links to it
```

GitHub renders the Markdown but shows wikilinks as plain text.

## Rules in brief

The full contract is [docs/CONVENTIONS.md](../docs/CONVENTIONS.md), sections 2 and 4.

- **Names.** File name is kebab-case and unique across the whole vault (`HOME.md` is the one
  exception to lower case). The `id` is `kb-` plus the lower-case file name. Never rename a note
  without updating its `id` and every link to it.
- **Front matter.** `id`, `title`, `type`, `domain`, `tags`, plus `difficulty`, `status`,
  `prerequisites`, `next`, `verified`, `updated`; optionally `aliases`, `sources` and a one-line
  `summary` (otherwise the first sentence of the note is used). `verified` records only what was
  really run.
- **Shape.** One concept, 150 to 600 words, an H1 equal to `title`, self-contained.
- **Links.** `[[file-name]]`, `[[file-name|label]]`, `[[file-name#Heading]]` inside the vault; inside
  a table write `[[file-name\|label]]`. Anything outside the vault gets a relative Markdown link.
  Aliases help search but `[[alias]]` does not resolve: link the file name.
- **Structure.** Every note ends with `## Related` (maps, glossaries and templates exempt) and is
  linked from at least one map.
- **No copied prose.** Link to the textbook chapter instead of repeating it.

## Adding a note

1. Search first (`INDEX.md`, or `grep`) so that you extend a note instead of duplicating it.
2. Add its file name to a group in [`_meta/vault-manifest.yaml`](_meta/vault-manifest.yaml). The
   group decides its folder and map.
3. Copy the matching file from `_meta/templates/` (`note`, `moc`, `procedure`, `reference`,
   `glossary`) into that folder under the new name. Set `id`, `title` and `type`, fill the sections
   and remove the comments.
4. Link it from its map in `00-maps/`.
5. Run the three scripts below, fix what they report, and commit the note together with the
   regenerated index files.

## The scripts

Python 3.10+ with PyYAML. Run from `knowledge-base/`; each has `--help` and accepts `--vault DIR`.

```bash
python3 scripts/validate_links.py                 # names, ids, links, Related, maps
python3 scripts/validate_links.py c/ --strict     # one folder; unwritten targets are errors
python3 scripts/validate_links.py --json
python3 scripts/build_index.py                    # INDEX.md, _meta/index.json, _meta/chunks.jsonl
python3 scripts/build_index.py --check            # exit 1 if those files are stale
python3 scripts/find_duplicates.py                # repeated ids/titles/aliases, similar text
python3 scripts/find_duplicates.py --threshold 0.1 --containment 0.25 --top 20
python3 -m pytest scripts/tests                   # tests of the scripts (needs pytest)
```

`validate_links.py` treats a link to a note that is in the manifest but not yet written as a warning,
and a link to anything else as an error. `find_duplicates.py` compares runs of five words of prose,
against other notes and against `../textbooks/*/*/README.md`. It reports *Jaccard* similarity and
*containment* (how much of the shorter text appears in the longer one, which is what catches a note
pasted out of a chapter). A finding is a prompt to read both files, not proof of a problem.

## Using the vault with a local model

`build_index.py` writes two files so that a retrieval tool never has to parse Markdown. Rebuild them
after editing notes. Templates, READMEs and `INDEX.md` are not included.

| File | One record per | Fields |
|---|---|---|
| `_meta/index.json` (`notes` array) | note | `id`, `title`, `type`, `domain`, `tags`, `aliases`, `path`, `words`, `summary`, `outbound_links`, `unresolved_links`, `backlinks`, `headings` |
| `_meta/chunks.jsonl` | heading-level section | `id`, `note_id`, `heading_path`, `text` |

Links in `outbound_links` and `backlinks` are note ids. Wikilinks and Markdown links in chunk prose
are reduced to their labels; code is left as written. Chunk ids are built from the note id and the
heading path, so they change when a heading is renamed.

A typical retrieval loop, using whatever embedding model you run locally:

1. Embed `" > ".join(heading_path) + "\n" + text` for every chunk and store the vector under the
   chunk `id`, with a hash of the text so that only changed chunks are embedded again.
2. Embed the question, take the nearest chunks, and join `note_id` to `index.json` for title and path.
3. Optionally add the summaries of `outbound_links` and `backlinks` as context.
4. Have the model cite `path`, and read the note yourself before trusting the answer.

Without any model, the same files answer keyword queries:

```bash
# run from knowledge-base/
python3 - volatile interrupt <<'PY'
import json, sys
words = [w.lower() for w in sys.argv[1:]]
rows = [json.loads(line) for line in open("_meta/chunks.jsonl", encoding="utf-8")]
def score(row):
    text = (" ".join(row["heading_path"]) + " " + row["text"]).lower()
    return sum(word in text for word in words), sum(text.count(word) for word in words)
for row in sorted((r for r in rows if score(r)[0]), key=score, reverse=True)[:5]:
    print(row["id"])
PY
```

## Prerequisites

A text editor is enough to read. The scripts need Python 3.10+ and PyYAML; their tests need pytest.
Obsidian is optional (free of charge, but not open source).

## How it connects to the rest of Engineering OS

- **Textbook** ([table of contents](../textbooks/TABLE_OF_CONTENTS.md)): chapters explain from first
  principles; notes name their source chapters in `sources` and link to them.
- **Labs** (`../firmware-labs/`, `../hardware-labs/`): where a note's claim gets exercised. Keep
  `procedures/` open while working through one, and write what you learned back into a note.
- **`eng` CLI** (`../engineering-cli/`): reads the Markdown notes directly (front matter, headings,
  wikilinks) and is meant to expose them through `eng notes`. It does not need `index.json`; run
  `eng notes --help` to see what your copy supports.

## Status

To be completed by the integrator: note counts, the result of the three scripts on the finished
vault, and anything not implemented. Until then, [INDEX.md](INDEX.md) lists what exists and what is
still planned.
