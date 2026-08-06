import { Rng } from "./rng";
import { NICK_OF } from "./nicknames";
import {
  CARRIERS, CHARGES_CIVIL, CHARGES_FELONY, CHARGES_MISDEMEANOR, CHARGES_TRAFFIC,
  CITIES, EMAIL_DOMAINS, EMPLOYERS, FEMALE_FIRST, HIGH_SCHOOLS, JOB_TITLES,
  LICENSE_KINDS, MALE_FIRST, MIDDLE_INITIALS, NETWORKS, STREET_NAMES,
  STREET_TYPES, SURNAMES, UNIT_TYPES, UNIVERSITIES,
  type CityDef,
} from "./vocab";
import type {
  Address, CourtRecord, EmailRecord, FinancialRecord, Job, License, Person,
  Phone, Relation, School, Sex, WebProfile,
} from "./types";

const SEED = 0x5eed1e;
const HOUSEHOLD_COUNT = 950;
const NOW_YEAR = 2026;

function ym(year: number, month: number): string {
  return `${year}-${String(month).padStart(2, "0")}`;
}

function makeStreet(rng: Rng): string {
  const num = rng.int(1, 99) * 100 + rng.int(1, 99);
  const base = `${num} ${rng.pick(STREET_NAMES)} ${rng.pick(STREET_TYPES)}`;
  if (rng.chance(0.22)) {
    const unit = rng.pick(UNIT_TYPES);
    const id = rng.chance(0.5) ? String(rng.int(1, 40)) : `${rng.int(1, 12)}${rng.pick(["A", "B", "C", "D"])}`;
    return `${base} ${unit} ${id}`;
  }
  return base;
}

function makeAddress(rng: Rng, place: CityDef, from: string, to: string | null, line1?: string): Address {
  return {
    line1: line1 ?? makeStreet(rng),
    city: place.city,
    state: place.state,
    zip: rng.pick(place.zips),
    county: place.county,
    from,
    to,
  };
}

function makePhone(rng: Rng, place: CityDef, primary: boolean): Phone {
  const area = rng.pick(place.areaCodes);
  // 555-01xx is the reserved fictional-number block, which keeps every phone
  // number in this dataset from ever routing to a real line.
  const line = String(rng.int(0, 99)).padStart(2, "0");
  const type = rng.chance(0.7) ? "Mobile" : rng.chance(0.6) ? "Landline" : "VoIP";
  return {
    number: `(${area}) 555-01${line}`,
    type,
    carrier: rng.pick(CARRIERS),
    lastReported: ym(rng.int(NOW_YEAR - 6, NOW_YEAR), rng.int(1, 12)),
    primary,
  };
}

function slug(first: string, last: string, rng: Rng): string {
  const styles = [
    () => `${first.toLowerCase()}.${last.toLowerCase()}`,
    () => `${first.toLowerCase()}${last.toLowerCase()}`,
    () => `${first[0].toLowerCase()}${last.toLowerCase()}`,
    () => `${first.toLowerCase()}_${last.toLowerCase()}${rng.int(1, 99)}`,
    () => `${first.toLowerCase()}${rng.int(10, 99)}`,
    () => `${last.toLowerCase()}.${first[0].toLowerCase()}`,
  ];
  return rng.pick(styles)();
}

function makeEmails(rng: Rng, first: string, last: string): EmailRecord[] {
  const n = rng.int(1, 3);
  const out: EmailRecord[] = [];
  for (let i = 0; i < n; i++) {
    out.push({
      address: `${slug(first, last, rng)}@${rng.pick(EMAIL_DOMAINS)}`,
      lastReported: ym(rng.int(NOW_YEAR - 8, NOW_YEAR), rng.int(1, 12)),
      breached: rng.chance(0.3),
    });
  }
  return out;
}

function makeJobs(rng: Rng, age: number): Job[] {
  if (age < 18) return [];
  const n = rng.int(0, 3);
  const out: Job[] = [];
  let cursor = NOW_YEAR - rng.int(0, 3);
  for (let i = 0; i < n; i++) {
    const span = rng.int(1, 7);
    const startYear = cursor - span;
    if (startYear < NOW_YEAR - age + 17) break;
    out.push({
      title: rng.pick(JOB_TITLES),
      employer: rng.pick(EMPLOYERS),
      from: ym(startYear, rng.int(1, 12)),
      to: i === 0 && rng.chance(0.6) ? null : ym(cursor, rng.int(1, 12)),
    });
    cursor = startYear - rng.int(0, 1);
  }
  return out;
}

function makeSchools(rng: Rng, age: number): School[] {
  if (age < 18) return [];
  const out: School[] = [];
  const hsYear = NOW_YEAR - age + 18;
  if (rng.chance(0.75)) {
    out.push({ name: rng.pick(HIGH_SCHOOLS), kind: "High School", gradYear: hsYear });
  }
  if (age >= 22 && rng.chance(0.5)) {
    out.push({
      name: rng.pick(UNIVERSITIES),
      kind: rng.chance(0.65) ? "University" : rng.chance(0.5) ? "Community College" : "Trade School",
      gradYear: hsYear + rng.int(2, 6),
    });
  }
  return out;
}

function caseNo(rng: Rng, year: number, prefix: string): string {
  return `${year}-${prefix}-${String(rng.int(1000, 99999)).padStart(5, "0")}`;
}

function makeCourt(rng: Rng, age: number, place: CityDef): CourtRecord[] {
  if (age < 18) return [];
  const out: CourtRecord[] = [];
  const jurisdiction = `${place.county} County ${rng.chance(0.5) ? "Superior Court" : "District Court"}, ${place.state}`;

  // Most records in a set like this are traffic, a minority are criminal.
  const trafficCount = rng.chance(0.45) ? rng.int(1, 3) : 0;
  for (let i = 0; i < trafficCount; i++) {
    const year = rng.int(NOW_YEAR - 12, NOW_YEAR - 1);
    out.push({
      id: `t${i}`,
      kind: "Traffic",
      caseNumber: caseNo(rng, year, "TR"),
      jurisdiction,
      filed: ym(year, rng.int(1, 12)),
      charge: rng.pick(CHARGES_TRAFFIC),
      category: "Infraction",
      disposition: rng.chance(0.75) ? "Convicted" : "Dismissed",
      sentence: rng.chance(0.8) ? `Fine $${rng.int(75, 480)}` : null,
    });
  }

  if (rng.chance(0.18)) {
    const n = rng.int(1, 2);
    for (let i = 0; i < n; i++) {
      const felony = rng.chance(0.25);
      const year = rng.int(NOW_YEAR - 15, NOW_YEAR - 1);
      const disposition = rng.pick(["Convicted", "Dismissed", "Pending", "Acquitted", "Deferred"] as const);
      out.push({
        id: `c${i}`,
        kind: "Criminal",
        caseNumber: caseNo(rng, year, felony ? "FE" : "MD"),
        jurisdiction,
        filed: ym(year, rng.int(1, 12)),
        charge: felony ? rng.pick(CHARGES_FELONY) : rng.pick(CHARGES_MISDEMEANOR),
        category: felony ? "Felony" : "Misdemeanor",
        disposition,
        sentence:
          disposition === "Convicted"
            ? felony
              ? `${rng.int(1, 5)} yr custody, ${rng.int(1, 3)} yr probation`
              : rng.chance(0.5)
                ? `${rng.int(10, 180)} days jail (suspended)`
                : `Probation ${rng.int(6, 36)} months, fine $${rng.int(250, 2500)}`
            : null,
      });
    }
  }

  if (rng.chance(0.12)) {
    const year = rng.int(NOW_YEAR - 10, NOW_YEAR - 1);
    out.push({
      id: "v0",
      kind: "Civil",
      caseNumber: caseNo(rng, year, "CV"),
      jurisdiction,
      filed: ym(year, rng.int(1, 12)),
      charge: rng.pick(CHARGES_CIVIL),
      category: "Civil",
      disposition: rng.chance(0.5) ? "Dismissed" : "Convicted",
      sentence: null,
    });
  }

  return out.sort((a, b) => b.filed.localeCompare(a.filed));
}

function makeFinancial(rng: Rng, age: number, place: CityDef): FinancialRecord[] {
  if (age < 22) return [];
  const out: FinancialRecord[] = [];
  const jurisdiction = `${place.county} County, ${place.state}`;
  if (rng.chance(0.07)) {
    const year = rng.int(NOW_YEAR - 14, NOW_YEAR - 2);
    out.push({
      id: "b0",
      kind: "Bankruptcy",
      caseNumber: caseNo(rng, year, rng.chance(0.7) ? "BK7" : "BK13"),
      filed: ym(year, rng.int(1, 12)),
      jurisdiction,
      amount: rng.int(12, 240) * 1000,
      status: rng.chance(0.8) ? "Discharged" : "Dismissed",
    });
  }
  if (rng.chance(0.1)) {
    const year = rng.int(NOW_YEAR - 10, NOW_YEAR - 1);
    out.push({
      id: "l0",
      kind: rng.chance(0.5) ? "Lien" : "Judgment",
      caseNumber: caseNo(rng, year, "LN"),
      filed: ym(year, rng.int(1, 12)),
      jurisdiction,
      amount: rng.int(800, 68000),
      status: rng.chance(0.55) ? "Satisfied" : "Open",
    });
  }
  return out;
}

function makeLicenses(rng: Rng, age: number, state: string): License[] {
  if (age < 20 || !rng.chance(0.35)) return [];
  const n = rng.int(1, 2);
  return rng.sample(LICENSE_KINDS, n).map((kind) => ({
    kind,
    number: `${state}-${rng.int(100000, 999999)}`,
    state,
    status: rng.chance(0.65) ? "Active" : rng.chance(0.5) ? "Expired" : "Lapsed",
    issued: ym(rng.int(NOW_YEAR - age + 20, NOW_YEAR - 1), rng.int(1, 12)),
  }));
}

function makeProfiles(rng: Rng, first: string, last: string): WebProfile[] {
  const n = rng.int(0, 4);
  return rng.sample(NETWORKS, n).map((net) => {
    const handle = slug(first, last, rng);
    return { network: net.network, handle, url: `${net.base}${handle}` };
  });
}

function makeAliases(rng: Rng, first: string, last: string, sex: Sex, maidenName: string | null): string[] {
  const out: string[] = [];
  const nick = NICK_OF[first];
  if (nick && rng.chance(0.6)) out.push(`${nick} ${last}`);
  if (maidenName && sex === "F") out.push(`${first} ${maidenName}`);
  if (rng.chance(0.25)) out.push(`${first} ${rng.pick(MIDDLE_INITIALS)} ${last}`);
  return out;
}

interface Draft {
  person: Person;
  /** Relations are wired after every household member exists. */
  pending: { targetIndexInHousehold: number; kind: Relation["kind"] }[];
}

/**
 * Builds one household: a couple (sometimes single), their children, and
 * occasionally an adult parent. Members share a current address and surname so
 * that "relatives" on a report are real, cross-linkable records.
 */
function buildHousehold(rng: Rng, hid: string, idBase: number): Draft[] {
  const place = rng.pick(CITIES);
  const surname = rng.pick(SURNAMES);
  const sharedStreet = makeStreet(rng);
  const drafts: Draft[] = [];

  const hasCouple = rng.chance(0.62);
  const childCount = rng.chance(0.6) ? rng.int(1, 3) : 0;
  const hasElder = rng.chance(0.14);

  const headSex: Sex = rng.chance(0.5) ? "M" : "F";
  const headAge = rng.int(28, 66);

  const makePerson = (sex: Sex, age: number, opts: { maiden?: string | null } = {}): Person => {
    const first = sex === "M" ? rng.pick(MALE_FIRST) : rng.pick(FEMALE_FIRST);
    const bornYear = NOW_YEAR - age;
    const bornMonth = rng.int(1, 12);
    const id = `p${idBase + drafts.length}`;

    // Address history: current shared address plus a few prior ones.
    const moveInYear = Math.min(NOW_YEAR - 1, bornYear + rng.int(0, Math.max(1, age - 1)));
    const addresses: Address[] = [
      makeAddress(rng, place, ym(moveInYear, rng.int(1, 12)), null, sharedStreet),
    ];
    if (age >= 20) {
      const priorCount = rng.int(1, 3);
      let cursor = moveInYear;
      for (let i = 0; i < priorCount; i++) {
        const span = rng.int(1, 6);
        const start = cursor - span;
        if (start < bornYear + 17) break;
        const priorPlace = rng.chance(0.55) ? place : rng.pick(CITIES);
        addresses.push(
          makeAddress(rng, priorPlace, ym(start, rng.int(1, 12)), ym(cursor, rng.int(1, 12))),
        );
        cursor = start;
      }
    }

    const phoneCount = age >= 16 ? rng.int(1, 3) : 0;
    const phones: Phone[] = [];
    for (let i = 0; i < phoneCount; i++) phones.push(makePhone(rng, place, i === 0));

    return {
      id,
      first,
      middle: rng.chance(0.55) ? rng.pick(MIDDLE_INITIALS) : null,
      last: surname,
      suffix: sex === "M" && rng.chance(0.05) ? rng.pick(["Jr", "Sr", "II", "III"]) : null,
      aliases: makeAliases(rng, first, surname, sex, opts.maiden ?? null),
      sex,
      bornYear,
      bornMonth,
      deceased: age > 74 && rng.chance(0.25),
      addresses,
      phones,
      emails: age >= 13 ? makeEmails(rng, first, surname) : [],
      jobs: makeJobs(rng, age),
      schools: makeSchools(rng, age),
      court: makeCourt(rng, age, place),
      financial: makeFinancial(rng, age, place),
      licenses: makeLicenses(rng, age, place.state),
      profiles: age >= 14 ? makeProfiles(rng, first, surname) : [],
      relations: [],
      householdId: hid,
    };
  };

  drafts.push({ person: makePerson(headSex, headAge), pending: [] });

  if (hasCouple) {
    const spouseSex: Sex = headSex === "M" ? "F" : "M";
    const spouseAge = Math.max(22, headAge + rng.int(-8, 8));
    drafts.push({
      person: makePerson(spouseSex, spouseAge, { maiden: rng.pick(SURNAMES) }),
      pending: [],
    });
    drafts[0].pending.push({ targetIndexInHousehold: 1, kind: "Spouse" });
    drafts[1].pending.push({ targetIndexInHousehold: 0, kind: "Spouse" });
  }

  const parentIndexes = drafts.map((_, i) => i);
  const childIndexes: number[] = [];
  for (let c = 0; c < childCount; c++) {
    const childAge = rng.int(2, Math.max(3, headAge - 20));
    const childSex: Sex = rng.chance(0.5) ? "M" : "F";
    const idx = drafts.length;
    drafts.push({ person: makePerson(childSex, childAge), pending: [] });
    childIndexes.push(idx);
    for (const p of parentIndexes) {
      drafts[p].pending.push({ targetIndexInHousehold: idx, kind: "Child" });
      drafts[idx].pending.push({ targetIndexInHousehold: p, kind: "Parent" });
    }
  }
  for (const a of childIndexes) {
    for (const b of childIndexes) {
      if (a < b) {
        drafts[a].pending.push({ targetIndexInHousehold: b, kind: "Sibling" });
        drafts[b].pending.push({ targetIndexInHousehold: a, kind: "Sibling" });
      }
    }
  }

  if (hasElder) {
    const elderSex: Sex = rng.chance(0.5) ? "M" : "F";
    const idx = drafts.length;
    drafts.push({ person: makePerson(elderSex, headAge + rng.int(20, 32)), pending: [] });
    drafts[idx].pending.push({ targetIndexInHousehold: 0, kind: "Child" });
    drafts[0].pending.push({ targetIndexInHousehold: idx, kind: "Parent" });
  }

  return drafts;
}

function buildDataset(): Person[] {
  const rng = new Rng(SEED);
  const all: Person[] = [];
  const households: Draft[][] = [];

  for (let h = 0; h < HOUSEHOLD_COUNT; h++) {
    const drafts = buildHousehold(rng, `h${h}`, all.length);
    households.push(drafts);
    for (const d of drafts) all.push(d.person);
  }

  // Resolve intra-household relations now that every id exists.
  for (const drafts of households) {
    for (const d of drafts) {
      for (const p of d.pending) {
        const target = drafts[p.targetIndexInHousehold];
        if (target) d.person.relations.push({ personId: target.person.id, kind: p.kind });
      }
    }
  }

  // A sprinkle of cross-household "possible associates" — former roommates,
  // co-workers, people who shared an address. These are the weak links that
  // make the graph interesting to walk.
  const adults = all.filter((p) => NOW_YEAR - p.bornYear >= 20);
  for (const person of adults) {
    if (!rng.chance(0.5)) continue;
    const n = rng.int(1, 3);
    for (let i = 0; i < n; i++) {
      const other = rng.pick(adults);
      if (other.id === person.id || other.householdId === person.householdId) continue;
      if (person.relations.some((r) => r.personId === other.id)) continue;
      person.relations.push({ personId: other.id, kind: "Associate" });
      other.relations.push({ personId: person.id, kind: "Associate" });
    }
  }

  return all;
}

let cache: Person[] | null = null;

export function getPeople(): Person[] {
  if (!cache) cache = buildDataset();
  return cache;
}

export function getPerson(id: string): Person | undefined {
  return getPeople().find((p) => p.id === id);
}

export function datasetStats() {
  const people = getPeople();
  return {
    people: people.length,
    addresses: people.reduce((n, p) => n + p.addresses.length, 0),
    phones: people.reduce((n, p) => n + p.phones.length, 0),
    court: people.reduce((n, p) => n + p.court.length, 0),
    cities: new Set(people.map((p) => p.addresses[0]?.city)).size,
  };
}
