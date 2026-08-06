import type { Broker, SearchablePerson } from "./types";

const enc = encodeURIComponent;

/** "John", "Smith" -> "john-smith" */
function slug(...parts: string[]): string {
  return parts
    .join(" ")
    .trim()
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, "-")
    .replace(/^-|-$/g, "");
}

function hasName(p: SearchablePerson): boolean {
  return Boolean(p.first.trim() && p.last.trim());
}

/**
 * Major US people-search sites and data brokers, with the page each one uses
 * for removal requests.
 *
 * These URLs and URL patterns drift — sites reorganise, rename their opt-out
 * flow, or drop it behind a support portal. Treat every link as a starting
 * point, not a guarantee, and prefer the site's own search box if a generated
 * search URL 404s.
 */
export const BROKERS: Broker[] = [
  {
    id: "truepeoplesearch",
    name: "TruePeopleSearch",
    site: "https://www.truepeoplesearch.com",
    optOut: "https://www.truepeoplesearch.com/removal",
    method: "web-form",
    notes:
      "Find your record first, then paste its URL into the removal form. Asks for an email to confirm.",
    publishes: ["Full address", "Address history", "Phone numbers", "Relatives", "Age"],
    sensitivity: "high",
    turnaround: "Usually within 24 hours",
    searchUrl: (p) =>
      hasName(p)
        ? `https://www.truepeoplesearch.com/results?name=${enc(`${p.first} ${p.last}`)}` +
          (p.city || p.state ? `&citystatezip=${enc([p.city, p.state].filter(Boolean).join(", "))}` : "")
        : null,
  },
  {
    id: "fastpeoplesearch",
    name: "FastPeopleSearch",
    site: "https://www.fastpeoplesearch.com",
    optOut: "https://www.fastpeoplesearch.com/removal",
    method: "web-form",
    notes: "Same operator family as TruePeopleSearch. Removal is per-record, so check for duplicates.",
    publishes: ["Full address", "Address history", "Phone numbers", "Relatives", "Email addresses"],
    sensitivity: "high",
    turnaround: "Usually within 72 hours",
    searchUrl: (p) =>
      hasName(p)
        ? `https://www.fastpeoplesearch.com/name/${slug(p.first, p.last)}` +
          (p.city && p.state ? `_${slug(p.city)}-${slug(p.state)}` : "")
        : null,
  },
  {
    id: "whitepages",
    name: "Whitepages",
    site: "https://www.whitepages.com",
    optOut: "https://www.whitepages.com/suppression-requests",
    method: "web-form",
    notes:
      "Requires you to locate your listing and confirm by phone call or text to the number on the record.",
    publishes: ["Current address", "Phone numbers", "Age range", "Relatives"],
    sensitivity: "high",
    turnaround: "24 hours to a few days",
    searchUrl: (p) =>
      hasName(p)
        ? `https://www.whitepages.com/name/${slug(p.first, p.last)}` +
          (p.city && p.state ? `/${slug(p.city)}-${slug(p.state)}` : "")
        : null,
  },
  {
    id: "spokeo",
    name: "Spokeo",
    site: "https://www.spokeo.com",
    optOut: "https://www.spokeo.com/optout",
    method: "web-form",
    notes: "Paste the URL of your profile plus an email address. Confirm via the emailed link.",
    publishes: ["Address history", "Phone numbers", "Email addresses", "Relatives", "Social profiles"],
    sensitivity: "high",
    turnaround: "Around 72 hours",
    searchUrl: (p) => (hasName(p) ? `https://www.spokeo.com/${slug(p.first, p.last)}` : null),
  },
  {
    id: "beenverified",
    name: "BeenVerified",
    site: "https://www.beenverified.com",
    optOut: "https://www.beenverified.com/app/optout/search",
    method: "web-form",
    notes: "Search your name in the opt-out tool itself, claim the record, then confirm by email.",
    publishes: ["Address history", "Phone numbers", "Relatives", "Court records", "Assets"],
    sensitivity: "high",
    turnaround: "Up to 24 hours after email confirmation",
  },
  {
    id: "peoplefinders",
    name: "PeopleFinders",
    site: "https://www.peoplefinders.com",
    optOut: "https://www.peoplefinders.com/opt-out",
    method: "web-form",
    notes: "Locate the record, then submit it through the opt-out page.",
    publishes: ["Address history", "Phone numbers", "Relatives", "Age"],
    sensitivity: "high",
    turnaround: "A few days",
    searchUrl: (p) => (hasName(p) ? `https://www.peoplefinders.com/name/${slug(p.first, p.last)}` : null),
  },
  {
    id: "radaris",
    name: "Radaris",
    site: "https://radaris.com",
    optOut: "https://radaris.com/removal",
    method: "account-required",
    notes:
      "Among the more stubborn ones. Typically wants you to claim the profile and verify a phone number; listings have a habit of reappearing.",
    publishes: ["Address history", "Phone numbers", "Relatives", "Employment", "Property records"],
    sensitivity: "high",
    turnaround: "Days, and worth re-checking later",
    searchUrl: (p) => (hasName(p) ? `https://radaris.com/p/${slug(p.first)}/${slug(p.last)}/` : null),
  },
  {
    id: "instantcheckmate",
    name: "Instant Checkmate",
    site: "https://www.instantcheckmate.com",
    optOut: "https://www.instantcheckmate.com/opt-out",
    method: "web-form",
    notes: "Email-confirmed opt-out. Shares an operator with several sibling sites.",
    publishes: ["Address history", "Phone numbers", "Criminal records", "Relatives"],
    sensitivity: "high",
    turnaround: "Around 48 hours",
  },
  {
    id: "truthfinder",
    name: "TruthFinder",
    site: "https://www.truthfinder.com",
    optOut: "https://www.truthfinder.com/opt-out",
    method: "web-form",
    notes: "Find the record, submit it, confirm by email.",
    publishes: ["Address history", "Phone numbers", "Criminal records", "Relatives", "Social profiles"],
    sensitivity: "high",
    turnaround: "Around 48 hours",
  },
  {
    id: "intelius",
    name: "Intelius",
    site: "https://www.intelius.com",
    optOut: "https://www.intelius.com/opt-out",
    method: "web-form",
    notes: "Part of the same group as several other listings here; opting out of one does not clear the rest.",
    publishes: ["Address history", "Phone numbers", "Relatives", "Court records"],
    sensitivity: "high",
    turnaround: "Up to 7 days",
  },
  {
    id: "peoplelooker",
    name: "PeopleLooker",
    site: "https://www.peoplelooker.com",
    optOut: "https://www.peoplelooker.com/f/optout/search",
    method: "web-form",
    notes: "Sibling of BeenVerified; needs its own separate request.",
    publishes: ["Address history", "Phone numbers", "Relatives", "Social profiles"],
    sensitivity: "medium",
    turnaround: "Around 24 hours",
  },
  {
    id: "nuwber",
    name: "Nuwber",
    site: "https://nuwber.com",
    optOut: "https://nuwber.com/removal/link",
    method: "web-form",
    notes: "Paste your profile URL and confirm by email.",
    publishes: ["Full address", "Phone numbers", "Email addresses", "Relatives"],
    sensitivity: "high",
    turnaround: "A few days",
    searchUrl: (p) =>
      hasName(p) ? `https://nuwber.com/search?name=${enc(`${p.first} ${p.last}`)}` : null,
  },
  {
    id: "usphonebook",
    name: "USPhonebook",
    site: "https://www.usphonebook.com",
    optOut: "https://www.usphonebook.com/opt-out",
    method: "web-form",
    notes: "Phone-number oriented. Removal is by record URL.",
    publishes: ["Phone numbers", "Current address", "Relatives"],
    sensitivity: "medium",
    turnaround: "A few days",
  },
  {
    id: "cyberbackgroundchecks",
    name: "CyberBackgroundChecks",
    site: "https://www.cyberbackgroundchecks.com",
    optOut: "https://www.cyberbackgroundchecks.com/removal",
    method: "web-form",
    notes: "Record-URL based removal with email confirmation.",
    publishes: ["Full address", "Phone numbers", "Email addresses", "Relatives"],
    sensitivity: "high",
    turnaround: "Around 48 hours",
    searchUrl: (p) =>
      hasName(p)
        ? `https://www.cyberbackgroundchecks.com/people/${slug(p.first, p.last)}` +
          (p.state ? `/${slug(p.state)}` : "")
        : null,
  },
  {
    id: "mylife",
    name: "MyLife",
    site: "https://www.mylife.com",
    optOut: "https://www.mylife.com/ccpa/index.pubview",
    method: "email",
    notes:
      "Known for being awkward. The web route often stalls, and a written CCPA/CPRA request to their privacy contact tends to work better. Publishes a 'reputation score' that people particularly object to.",
    publishes: ["Address history", "Phone numbers", "Age", "Reputation score", "Relatives"],
    sensitivity: "high",
    turnaround: "Slow; expect to follow up",
  },
  {
    id: "infotracer",
    name: "InfoTracer",
    site: "https://infotracer.com",
    optOut: "https://infotracer.com/optout",
    method: "web-form",
    notes: "Aggregates court and vehicle records alongside contact details.",
    publishes: ["Address history", "Phone numbers", "Criminal records", "Vehicle records"],
    sensitivity: "high",
    turnaround: "A few days",
  },
  {
    id: "searchpeoplefree",
    name: "SearchPeopleFree",
    site: "https://www.searchpeoplefree.com",
    optOut: "https://www.searchpeoplefree.com/opt-out",
    method: "web-form",
    notes: "Record-URL based removal.",
    publishes: ["Full address", "Phone numbers", "Relatives", "Email addresses"],
    sensitivity: "medium",
    turnaround: "A few days",
    searchUrl: (p) =>
      hasName(p) ? `https://www.searchpeoplefree.com/find/${slug(p.first, p.last)}` : null,
  },
  {
    id: "ownerly",
    name: "Ownerly",
    site: "https://www.ownerly.com",
    optOut: "https://www.ownerly.com/optout",
    method: "web-form",
    notes: "Property-record angle, which means home address is the core of the listing.",
    publishes: ["Property records", "Address history", "Estimated home value"],
    sensitivity: "medium",
    turnaround: "A few days",
  },
  {
    id: "lexisnexis",
    name: "LexisNexis",
    site: "https://www.lexisnexis.com",
    optOut: "https://optout.lexisnexis.com",
    method: "web-form",
    notes:
      "A wholesale source rather than a consumer site — several downstream products draw on it, so this one is worth doing even though nothing is publicly visible. Suppression is restricted to specific eligibility categories.",
    publishes: ["Identity records", "Address history", "Relatives", "Supplied to third parties"],
    sensitivity: "high",
    turnaround: "Several weeks",
  },
  {
    id: "acxiom",
    name: "Acxiom / LiveRamp",
    site: "https://www.acxiom.com",
    optOut: "https://isapps.acxiom.com/optout/optout.aspx",
    method: "web-form",
    notes: "Marketing-data wholesaler. Feeds advertising audiences rather than a public search page.",
    publishes: ["Marketing profile", "Household demographics", "Purchase inferences"],
    sensitivity: "medium",
    turnaround: "Several weeks",
  },
  {
    id: "dataaxle",
    name: "Data Axle",
    site: "https://www.data-axle.com",
    optOut: "https://www.data-axle.com/ccpa-privacy-request/",
    method: "web-form",
    notes: "Compiles consumer and business records sold onward to other services.",
    publishes: ["Contact details", "Household data", "Business affiliations"],
    sensitivity: "medium",
    turnaround: "Several weeks",
  },
];

/** Official registries and bulk mechanisms that are not single brokers. */
export interface Registry {
  name: string;
  url: string;
  what: string;
  who: string;
}

export const REGISTRIES: Registry[] = [
  {
    name: "California data broker registry",
    url: "https://cppa.ca.gov/data_broker_registry/",
    what:
      "Every data broker doing business in California must register annually. The list is public, searchable, and far longer than the set above — useful for finding the brokers nobody writes about.",
    who: "Anyone can browse it, wherever you live",
  },
  {
    name: "California DELETE Act (DROP)",
    url: "https://cppa.ca.gov/",
    what:
      "A single deletion request that registered brokers are required to honour, instead of filing one opt-out per site. Check the CPPA site for current availability and the live request URL.",
    who: "California residents",
  },
  {
    name: "Vermont data broker registry",
    url: "https://bizfilings.vermont.gov/online/DatabrokerInquire/",
    what: "Vermont's public register of data brokers, with contact details for each.",
    who: "Anyone can browse it",
  },
  {
    name: "DMAchoice",
    url: "https://www.dmachoice.org",
    what: "Direct-mail marketing suppression, run by the industry association. Small fee, multi-year term.",
    who: "US residents",
  },
  {
    name: "OptOutPrescreen",
    url: "https://www.optoutprescreen.com",
    what:
      "Removes you from pre-screened credit and insurance offers, which is a common route for your address to circulate. Official, run by the consumer reporting agencies.",
    who: "US residents",
  },
];

export function brokerById(id: string): Broker | undefined {
  return BROKERS.find((b) => b.id === id);
}

/** Brokers whose listings are the ones worth clearing first. */
export function highPriority(): Broker[] {
  return BROKERS.filter((b) => b.sensitivity === "high");
}
