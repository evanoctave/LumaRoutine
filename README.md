# Veritrace

A people-search / background-report web app: search by name, phone, email, or address,
get a ranked list of matching records with confidence scores, and open a full report
covering addresses, contact details, relatives, employment, court filings, financial
filings, licences, and web profiles.

**The dataset is synthetic.** Records are generated locally from name and place word
lists on first load. Nothing here describes a real person, there is no backend, and no
request ever leaves the page. Every phone number sits inside the `555-01xx` block that
is reserved for fiction.

## Running it

```bash
npm install
npm run dev        # http://localhost:5173
```

```bash
npm run build      # typecheck + production build to dist/
npm run preview    # serve the built output
npm run typecheck  # tsc --noEmit on its own
```

## How the data works

`src/lib/dataset.ts` builds the index as **households** rather than loose rows: a
couple (sometimes a single parent), their children, occasionally a grandparent — sharing
a surname and a current address, with ages kept internally consistent. That is what
makes the relatives on a report link to real, walkable records. Cross-household
"possible associate" edges are layered on top, and the whole relation graph is
symmetric and free of dangling ids.

Generation runs off a seeded PRNG (`src/lib/rng.ts`), so the dataset is identical on
every reload — a saved report still resolves tomorrow. Changing `SEED` or
`HOUSEHOLD_COUNT` in `dataset.ts` produces a different but equally stable world.
Current defaults yield roughly 2,700 people across 48 metro areas.

## How matching works

`src/lib/search.ts`. Four modes, each scored on its own terms:

- **Name** — first and last scored separately then blended, surname weighted slightly
  heavier. Exact hits rank highest, then nickname equivalents (Bob/Robert), then
  prefixes, then one- and two-character edit-distance near misses. A single letter is
  read as an initial. Aliases and maiden names are matched as alternate name forms, and
  a hit through one is labelled as such in the results.
- **Phone** — digits only, so formatting is irrelevant. Full match outranks a
  trailing-seven-digit match.
- **Email** — exact address, or a fragment of five or more characters. Note that emails
  deliberately bypass `normalize()`, which strips `@` and `.`.
- **Address** — street as substring, city as prefix; a current address outranks a
  former one.

City, state, and age act as **filters**, not hints: naming a location the person has no
recorded tie to drops them from the results entirely. Scores are a weighted average over
only the fields actually supplied, so an exact name match is not penalised for a
location the user never entered — and a name with nothing corroborating it is capped
below the top of the range, because plenty of people share one.

Nickname equivalence lives in one place (`src/lib/nicknames.ts`) and is used by both the
search engine and the alias generator, so a generated alias is always searchable.

## Layout

```
src/
  lib/
    types.ts       record and query types
    vocab.ts       name / place / charge word lists
    rng.ts         seeded PRNG
    dataset.ts     household-based record generator
    nicknames.ts   shared nickname equivalence
    search.ts      scoring and matching for all four modes
    examples.ts    homepage example searches, derived from the data
    query.ts       query <-> URL-param serialisation
    format.ts      date / name / currency formatting
    storage.ts     saved reports + recent searches (localStorage)
  components/
    SearchForm.tsx four-mode search form
    PersonCard.tsx result row with confidence and match reasons
  pages/
    Home.tsx  Results.tsx  Report.tsx  Saved.tsx  About.tsx  NotFound.tsx
```

The search query lives in the URL, so any result set is linkable and the back button
behaves. Saved reports and recent searches are kept in `localStorage`; there is nothing
server-side to keep them in.

React 18 + TypeScript on Vite, with react-router. No UI kit, no data library, no runtime
dependencies beyond React and the router.

## If you point this at real data

This is an interface demonstration, and the generator is the only data source it has.
Swapping in a live records feed changes what the project *is*, legally: in the US, data
assembled to judge someone's eligibility for employment, housing, credit, or insurance
may only be furnished by a consumer reporting agency under the Fair Credit Reporting
Act, with the accuracy obligations and dispute process that status carries. Most
people-search products are explicitly **not** CRAs and are contractually barred from
those uses. State data-broker registration, deletion rights, and the upstream source's
own licence terms all apply as well. Work that through before the UI, not after.
