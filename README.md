# Veritrace

Two halves that explain each other.

**People search** (`/`) — search by name, phone, email, or address; get ranked matches
with confidence scores; open a full report covering addresses, contacts, relatives,
employment, court filings, financial filings, licences, and web profiles. Runs entirely
on a **synthetic dataset** generated locally. Nothing in it describes a real person, and
every phone number sits inside the `555-01xx` block reserved for fiction.

**My exposure** (`/exposure`) — the same thing pointed at yourself, with real data. Enter
your details and it checks your email against known breaches, tests a password against
the compromised-password corpus, gives you the searches worth running on your own name,
and walks you through the data brokers publishing your address — with per-broker removal
tracking so you can tell which opt-outs you filed and which ones ignored you.

The first half shows you what a dossier on you looks like. The second helps you shrink it.

## Running it

```bash
npm install
npm run dev        # http://localhost:5173 — includes the /api routes
```

```bash
npm run build      # typecheck + production build to dist/
npm start          # serve dist/ + /api routes on http://localhost:4173
npm run typecheck  # tsc --noEmit on its own
```

`npm run preview` also works, but it serves static files only — the breach endpoint needs
`npm start` (or `npm run dev`), which mount the same handlers from `server/api.mjs`.

### Optional configuration

Everything runs without any configuration; the breach check simply reports itself as
unconfigured. To enable it, copy `.env.example` and set:

- `HIBP_API_KEY` — a [Have I Been Pwned API key](https://haveibeenpwned.com/API/Key), a
  few dollars a month. Held server-side only and never sent to the browser.
- `HIBP_MOCK=1` — serve fixture breach data instead of calling out. Used by the tests.
- `PWNED_MOCK=1` — same idea for the password range endpoint.

## The exposure scanner

### What it actually does

The honest split matters here, because "OSINT tool" covers a lot of things that don't work:

- **Breach lookup — a real API call.** Your email goes to `/api/breaches`, which forwards
  it to HIBP with the server's key. Results are cached for ten minutes and requests are
  serialised with a 1.6s gap, since HIBP rate-limits and asks callers to behave.
- **Password check — a real API call, and your password never leaves the machine.** It is
  SHA-1'd in the browser; only the **first five hex characters** of that hash are sent.
  The service returns every leaked hash sharing that prefix — hundreds of them — and the
  comparison happens locally. It cannot see your password, and cannot tell which of the
  candidates you were asking about. This is the k-anonymity model the range API is built
  for, and the UI shows you the exact five characters that were transmitted.
- **Broker listings — links, not scraping.** Broker sites forbid automated access and
  block it from browsers anyway, so the app builds a direct URL to your likely listing on
  each site and you look yourself. Where a site has no stable URL pattern, you get its
  search page instead.
- **Search surface — generated queries.** Ready-made engine queries, including a single
  `site:` query across a dozen broker domains, plus document-type and username-reuse
  searches. You click and read the results; scraping result pages is both CORS-blocked
  and against terms.

### Removal tracking

Finding listings is the easy part — the tedium is remembering which of two dozen opt-outs
you filed. Each broker carries a status (not checked / listed / not listed / removal
requested / removed), a free-text note for reference numbers, and, once you mark a removal
requested, a follow-up date two weeks out. Anything past that date is flagged, because
brokers routinely ignore the first request and listings reappear months later.

All of it lives in `localStorage`. There is no account and no server-side storage.

### Caveats worth reading

Opt-out URLs and page layouts drift constantly — sites reorganise, rename their flow, or
move it behind a support portal. Treat every link as a starting point; if one 404s, search
the site name plus "opt out". The broker list in `src/lib/exposure/brokers.ts` covers the
major US operators, but the California registry linked in the app is far longer and is the
better source if you want to be thorough. Bulk routes (the DELETE Act, DMAchoice,
OptOutPrescreen) give more leverage per unit of effort than any single form.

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
    exposure/
      types.ts     broker, breach and progress types
      brokers.ts   broker registry: opt-out URLs, search URL builders
      queries.ts   search-engine probes + manual checks
      pwned.ts     Pwned Passwords k-anonymity client
      breaches.ts  HIBP client (via /api) + data-class triage
      profile.ts   your details + removal tracking (localStorage)
  components/
    SearchForm.tsx four-mode search form
    PersonCard.tsx result row with confidence and match reasons
  pages/
    Home.tsx  Results.tsx  Report.tsx  Saved.tsx  Exposure.tsx
    About.tsx  NotFound.tsx
server/
  api.mjs        /api handlers, shared by dev and prod
  index.mjs      dependency-free static + API server
```

The server exists for exactly one reason: the HIBP API needs a key and sends no CORS
headers, so a key shipped to the browser would be public. `vite.config.ts` mounts the same
handlers as dev middleware, so `npm run dev` and `npm start` behave identically rather than
the dev build quietly lacking an endpoint.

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
