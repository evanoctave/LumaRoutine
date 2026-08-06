import type { ExposureProfile, SearchProbe } from "./types";

const enc = encodeURIComponent;

function google(q: string): string {
  return `https://www.google.com/search?q=${enc(q)}`;
}
function bing(q: string): string {
  return `https://www.bing.com/search?q=${enc(q)}`;
}
function ddg(q: string): string {
  return `https://duckduckgo.com/?q=${enc(q)}`;
}

/** The people-search domains worth checking as a single site: query. */
const BROKER_DOMAINS = [
  "truepeoplesearch.com", "fastpeoplesearch.com", "whitepages.com", "spokeo.com",
  "beenverified.com", "peoplefinders.com", "radaris.com", "nuwber.com",
  "mylife.com", "usphonebook.com", "cyberbackgroundchecks.com", "searchpeoplefree.com",
];

/**
 * Builds the searches worth running against your own name. These are ordinary
 * search-engine queries — the app hands you the link and you look at the
 * results yourself, since scraping engine result pages from a browser is both
 * blocked by CORS and against their terms.
 */
export function buildProbes(p: ExposureProfile): SearchProbe[] {
  const name = `${p.first} ${p.last}`.trim();
  const hasName = Boolean(p.first.trim() && p.last.trim());
  const where = [p.city, p.state].filter(Boolean).join(" ");
  const out: SearchProbe[] = [];

  if (hasName) {
    out.push({
      label: "Exact name",
      engine: "Google",
      url: google(`"${name}"`),
      why: "The baseline. Quoted so you get the name as a phrase rather than the two words scattered.",
    });

    if (where) {
      out.push({
        label: "Name and location",
        engine: "Google",
        url: google(`"${name}" ${where}`),
        why: "Narrows to you rather than everyone who shares the name. This is the query someone looking for you would actually run.",
      });
    }

    out.push({
      label: "Name on people-search sites",
      engine: "Google",
      url: google(`"${name}" (${BROKER_DOMAINS.map((d) => `site:${d}`).join(" OR ")})`),
      why: "Finds broker listings without visiting each site. If a result appears here, that broker has a record to remove.",
    });

    out.push({
      label: "Exact name",
      engine: "Bing",
      url: bing(`"${name}"`),
      why: "Bing indexes some broker pages Google drops, and it backs several other engines.",
    });

    out.push({
      label: "Exact name",
      engine: "DuckDuckGo",
      url: ddg(`"${name}"`),
      why: "No personalisation, so it is closer to what a stranger sees than your logged-in Google results.",
    });

    out.push({
      label: "Name in documents",
      engine: "Google",
      url: google(`"${name}" (filetype:pdf OR filetype:xlsx OR filetype:docx OR filetype:csv)`),
      why: "Spreadsheets and PDFs are where names leak by accident — membership lists, meeting minutes, old rosters.",
    });
  }

  if (p.phone.trim()) {
    const digits = p.phone.replace(/\D/g, "");
    const pretty =
      digits.length === 10
        ? `(${digits.slice(0, 3)}) ${digits.slice(3, 6)}-${digits.slice(6)}`
        : p.phone.trim();
    out.push({
      label: "Phone number",
      engine: "Google",
      url: google(`"${pretty}" OR "${digits}"`),
      why: "Both formats, because sites are inconsistent. Turns up marketplace posts and directory entries.",
    });
  }

  if (p.email.trim()) {
    const email = p.email.trim();
    const localPart = email.split("@")[0];
    out.push({
      label: "Email address",
      engine: "Google",
      url: google(`"${email}"`),
      why: "Finds places you posted it publicly — forums, commit messages, mailing-list archives.",
    });
    if (localPart.length > 3) {
      out.push({
        label: "Username reuse",
        engine: "Google",
        url: google(`"${localPart}"`),
        why: "The part before the @ is often reused as a handle. Shows accounts that link back to you.",
      });
    }
  }

  return out;
}

/** Non-search checks the user does by hand. */
export interface ManualCheck {
  label: string;
  url: string;
  what: string;
}

export const MANUAL_CHECKS: ManualCheck[] = [
  {
    label: "Google Results about you",
    url: "https://myactivity.google.com/results-about-you",
    what:
      "Google's own tool: it monitors Search for your contact details and lets you request removal of results that expose your address, phone, or email. The most leverage for the least effort.",
  },
  {
    label: "Google removal request",
    url: "https://support.google.com/websearch/troubleshooter/3111061",
    what:
      "For a specific URL. Google will de-index pages exposing personal contact information, and doxxing content, even when the site itself will not take it down.",
  },
  {
    label: "Have I Been Pwned",
    url: "https://haveibeenpwned.com",
    what:
      "The site's own search box does the same email lookup this app does, without needing an API key. Worth running for any address you have used.",
  },
  {
    label: "Firefox Monitor / Mozilla Monitor",
    url: "https://monitor.mozilla.org",
    what: "Breach monitoring plus a paid removal service. The free breach scan is useful on its own.",
  },
  {
    label: "Reverse image search",
    url: "https://images.google.com",
    what:
      "Upload a profile photo you use publicly. Finds the other accounts using the same picture, which is how separate identities get linked together.",
  },
];
