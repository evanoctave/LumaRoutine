export type Sex = "M" | "F";

export interface Address {
  line1: string;
  city: string;
  state: string;
  zip: string;
  /** ISO year-month the record first appears, e.g. "2019-04" */
  from: string;
  /** null means "current" */
  to: string | null;
  county: string;
}

export interface Phone {
  number: string;
  type: "Mobile" | "Landline" | "VoIP";
  carrier: string;
  lastReported: string;
  primary: boolean;
}

export interface EmailRecord {
  address: string;
  lastReported: string;
  breached: boolean;
}

export interface Job {
  title: string;
  employer: string;
  from: string;
  to: string | null;
}

export interface School {
  name: string;
  kind: "High School" | "University" | "Community College" | "Trade School";
  gradYear: number;
}

export interface CourtRecord {
  id: string;
  kind: "Criminal" | "Traffic" | "Civil";
  caseNumber: string;
  jurisdiction: string;
  filed: string;
  charge: string;
  category: "Felony" | "Misdemeanor" | "Infraction" | "Civil";
  disposition: "Convicted" | "Dismissed" | "Pending" | "Acquitted" | "Deferred";
  sentence: string | null;
}

export interface FinancialRecord {
  id: string;
  kind: "Bankruptcy" | "Lien" | "Judgment";
  caseNumber: string;
  filed: string;
  jurisdiction: string;
  amount: number | null;
  status: "Discharged" | "Open" | "Satisfied" | "Dismissed";
}

export interface License {
  kind: string;
  number: string;
  state: string;
  status: "Active" | "Expired" | "Lapsed";
  issued: string;
}

export interface WebProfile {
  network: string;
  handle: string;
  url: string;
}

export interface Relation {
  personId: string;
  kind: "Parent" | "Child" | "Sibling" | "Spouse" | "Associate";
}

export interface Person {
  id: string;
  first: string;
  middle: string | null;
  last: string;
  suffix: string | null;
  aliases: string[];
  sex: Sex;
  /** Month-level precision only, matching how these records are normally published. */
  bornYear: number;
  bornMonth: number;
  deceased: boolean;
  addresses: Address[];
  phones: Phone[];
  emails: EmailRecord[];
  jobs: Job[];
  schools: School[];
  court: CourtRecord[];
  financial: FinancialRecord[];
  licenses: License[];
  profiles: WebProfile[];
  relations: Relation[];
  /** Set of household ids used by the generator to wire up relatives. */
  householdId: string;
}

export type SearchMode = "name" | "phone" | "email" | "address";

export interface NameQuery {
  mode: "name";
  first: string;
  last: string;
  city: string;
  state: string;
  ageMin: string;
  ageMax: string;
}

export interface PhoneQuery {
  mode: "phone";
  phone: string;
}

export interface EmailQuery {
  mode: "email";
  email: string;
}

export interface AddressQuery {
  mode: "address";
  line1: string;
  city: string;
  state: string;
}

export type Query = NameQuery | PhoneQuery | EmailQuery | AddressQuery;

export interface MatchReason {
  field: string;
  detail: string;
}

export interface SearchHit {
  person: Person;
  /** 0-100 */
  score: number;
  reasons: MatchReason[];
}
