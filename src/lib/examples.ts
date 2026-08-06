import { getPeople } from "./dataset";
import { NICK_OF } from "./nicknames";
import type { Query } from "./types";

export interface Example {
  label: string;
  hint: string;
  query: Query;
}

function nameQuery(first: string, last: string, city = "", state = ""): Query {
  return { mode: "name", first, last, city, state, ageMin: "", ageMax: "" };
}

/**
 * Example searches are derived from the generated data rather than hardcoded,
 * so a chip can never advertise a search that returns nothing.
 */
let cache: Example[] | null = null;

export function getExamples(): Example[] {
  if (cache) return cache;
  const people = getPeople();
  const out: Example[] = [];

  // 1. A person with the richest set of relatives — the most interesting report.
  const connected = [...people]
    .filter((p) => p.addresses.length > 2)
    .sort((a, b) => {
      const ar = a.relations.filter((r) => r.kind !== "Associate").length;
      const br = b.relations.filter((r) => r.kind !== "Associate").length;
      return br - ar;
    })[0];
  if (connected) {
    out.push({
      label: `${connected.first} ${connected.last}`,
      hint: "a full name",
      query: nameQuery(connected.first, connected.last),
    });
  }

  // 2. The busiest surname/state pair, for a multi-result list.
  const bucket = new Map<string, number>();
  for (const p of people) {
    const state = p.addresses[0]?.state;
    if (!state) continue;
    const key = `${p.last}|${state}`;
    bucket.set(key, (bucket.get(key) ?? 0) + 1);
  }
  const [topKey] = [...bucket.entries()].sort((a, b) => b[1] - a[1])[0] ?? [];
  if (topKey) {
    const [last, state] = topKey.split("|");
    out.push({
      label: `${last} in ${state}`,
      hint: "a surname statewide",
      query: nameQuery("", last, "", state),
    });
  }

  // 3. Someone whose first name has a nickname, searched by the nickname —
  //    demonstrates that Bob finds Robert.
  const nicknamed = people.find((p) => NICK_OF[p.first] !== undefined);
  if (nicknamed) {
    const nick = NICK_OF[nicknamed.first];
    out.push({
      label: `${nick} ${nicknamed.last}`,
      hint: `finds ${nicknamed.first}`,
      query: nameQuery(nick, nicknamed.last),
    });
  }

  // 4. A phone number that resolves to a household.
  const withPhone = people.find((p) => p.phones.length > 0);
  if (withPhone) {
    out.push({
      label: withPhone.phones[0].number,
      hint: "a phone number",
      query: { mode: "phone", phone: withPhone.phones[0].number },
    });
  }

  cache = out;
  return out;
}
