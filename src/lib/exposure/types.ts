/** Where a broker's listing sits on the "how bad is this" scale. */
export type Sensitivity = "high" | "medium" | "low";

/** How you get removed. */
export type OptOutMethod = "web-form" | "email" | "phone" | "postal" | "account-required";

export interface Broker {
  id: string;
  name: string;
  /** Landing page for the site itself. */
  site: string;
  /** Opt-out / suppression page. */
  optOut: string;
  method: OptOutMethod;
  /** Free-text notes: what they ask for, known friction. */
  notes: string;
  /** What they typically publish. Drives the sensitivity read. */
  publishes: string[];
  sensitivity: Sensitivity;
  /** Rough turnaround the site advertises or is commonly reported. */
  turnaround: string;
  /**
   * Builds a direct search URL for a person, when the site has a stable URL
   * pattern. Returns null when the site requires an interactive search, in
   * which case the UI sends the user to `site` instead.
   */
  searchUrl?: (p: SearchablePerson) => string | null;
}

export interface SearchablePerson {
  first: string;
  last: string;
  city: string;
  state: string;
}

/** Where the user has got to with one broker. */
export type ListingStatus =
  | "unchecked"
  | "listed"
  | "not-listed"
  | "requested"
  | "removed";

export interface BrokerProgress {
  status: ListingStatus;
  /** ISO date the status last changed. */
  updated: string;
  /** ISO date to check back, set when a removal is requested. */
  followUp: string | null;
  note: string;
}

export interface ExposureProfile {
  first: string;
  last: string;
  city: string;
  state: string;
  email: string;
  phone: string;
}

/** One breach as reported by the HIBP v3 API, narrowed to what we render. */
export interface Breach {
  name: string;
  title: string;
  domain: string;
  breachDate: string;
  addedDate: string;
  pwnCount: number;
  description: string;
  dataClasses: string[];
  isVerified: boolean;
  isSensitive: boolean;
  isFabricated: boolean;
  isRetired: boolean;
  logoPath: string;
}

export type BreachLookup =
  | { state: "idle" }
  | { state: "loading" }
  | { state: "unconfigured"; message: string }
  | { state: "error"; message: string }
  | { state: "done"; email: string; breaches: Breach[] };

export type PasswordLookup =
  | { state: "idle" }
  | { state: "loading" }
  | { state: "error"; message: string }
  | { state: "done"; count: number; prefixSent: string; suffixesChecked: number };

export interface SearchProbe {
  label: string;
  engine: string;
  url: string;
  why: string;
}
