import { Link } from "react-router-dom";
import { datasetStats } from "../lib/dataset";

export default function About() {
  const stats = datasetStats();

  return (
    <article className="prose">
      <h1>How it works</h1>

      <h2>The data is synthetic</h2>
      <p>
        Nothing in this app comes from a real source. On first load it generates{" "}
        {stats.people.toLocaleString()} records from name and place word lists using a seeded
        pseudo-random generator, so the dataset is byte-identical on every reload — a saved
        report still resolves tomorrow. No requests leave the page; there is no backend.
      </p>
      <p>
        Records are built as <strong>households</strong> rather than isolated rows: a couple,
        their children, sometimes a grandparent, sharing a surname and a current address. That
        is what makes the relative links on a report point at real, walkable records instead of
        dead ends. A scattering of cross-household "possible associate" links sits on top.
      </p>
      <p>
        Every phone number is inside the <code>555-01xx</code> block that is reserved for
        fiction, so no number here can dial a real line.
      </p>

      <h2>How matching works</h2>
      <p>Four search modes, each scored differently:</p>
      <ul>
        <li>
          <strong>Name</strong> — first and last are scored separately and blended, with the
          surname weighted a little heavier. Exact hits score highest, then nickname
          equivalents (Bob/Robert, Liz/Elizabeth), then prefixes, then one- and two-character
          edit-distance near misses. A single letter is read as an initial. Aliases and maiden
          names are matched as alternate name forms, and a hit through one is labelled as such.
        </li>
        <li>
          <strong>Phone</strong> — compared on digits only, so formatting is irrelevant. A full
          match outranks a trailing-seven-digit match.
        </li>
        <li>
          <strong>Email</strong> — exact address, or a fragment of five or more characters.
        </li>
        <li>
          <strong>Address</strong> — street matched as a substring, city as a prefix. A current
          address outranks a former one.
        </li>
      </ul>
      <p>
        City, state and age act as <em>filters</em>, not hints: if you name a location the
        person has no recorded tie to, they drop out entirely. A current address contributes
        more to the score than one from fifteen years ago, and every result lists the fields
        that actually matched, so a 62% guess never wears the same face as a 99% hit.
      </p>

      <h2>The other half: your own exposure</h2>
      <p>
        The search above is a demonstration on invented people. <Link to="/exposure">My
        exposure</Link> is the same idea turned around and pointed at you, with real data:
      </p>
      <ul>
        <li>
          <strong>Breach lookup.</strong> A real API call. Your email goes to this app's own
          server, which forwards it to Have I Been Pwned with an API key — the key stays
          server-side, because anything shipped to a browser is public.
        </li>
        <li>
          <strong>Password check.</strong> Also real, and your password never leaves the
          machine. It is hashed here, only the first five characters of the hash are sent, and
          the service replies with every leaked hash sharing that prefix. The match happens
          locally, so it never learns your password or which candidate you asked about.
        </li>
        <li>
          <strong>Broker listings.</strong> Links, not scraping — those sites forbid automated
          access and block it anyway. You get a direct URL to your likely listing on each one,
          plus its opt-out page, and you check with your own eyes.
        </li>
        <li>
          <strong>Removal tracking.</strong> Per-broker status, notes, and a follow-up date,
          because the hard part is not finding the listings but remembering which of two dozen
          opt-outs you filed and which ignored you.
        </li>
      </ul>

      <h2>What this is not</h2>
      <p>
        This is an interface demonstration. A real tool in this category is regulated: under the
        US Fair Credit Reporting Act, data assembled to judge someone's eligibility for
        employment, housing, credit, or insurance may only be sold by a consumer reporting
        agency, with the accuracy duties and dispute process that status carries. Most
        people-search products explicitly are not CRAs and may not be used for those decisions.
      </p>
      <p>
        If you swap the generator for a live records source, that regime — plus state
        data-broker registration, deletion rights, and the source's own licence terms — is the
        first thing to work through, ahead of any UI.
      </p>

      <h2>Stack</h2>
      <ul>
        <li>React 18 + TypeScript, Vite dev server and build</li>
        <li>react-router for routing; the search query lives in the URL, so results are linkable</li>
        <li>No runtime dependencies beyond React and the router — no UI kit, no data library</li>
        <li>Saved reports and recent searches in <code>localStorage</code></li>
      </ul>

      <p><Link className="btn btn--primary" to="/">Back to search</Link></p>
    </article>
  );
}
