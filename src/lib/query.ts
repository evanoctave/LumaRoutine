import type { Query, SearchMode } from "./types";

export function emptyQuery(mode: SearchMode): Query {
  switch (mode) {
    case "name": return { mode, first: "", last: "", city: "", state: "", ageMin: "", ageMax: "" };
    case "phone": return { mode, phone: "" };
    case "email": return { mode, email: "" };
    case "address": return { mode, line1: "", city: "", state: "" };
  }
}

export function queryToParams(q: Query): URLSearchParams {
  const p = new URLSearchParams();
  p.set("mode", q.mode);
  const add = (k: string, v: string) => {
    if (v.trim()) p.set(k, v.trim());
  };
  switch (q.mode) {
    case "name":
      add("first", q.first); add("last", q.last); add("city", q.city);
      add("state", q.state); add("ageMin", q.ageMin); add("ageMax", q.ageMax);
      break;
    case "phone": add("phone", q.phone); break;
    case "email": add("email", q.email); break;
    case "address": add("line1", q.line1); add("city", q.city); add("state", q.state); break;
  }
  return p;
}

export function paramsToQuery(p: URLSearchParams): Query {
  const raw = p.get("mode");
  const mode: SearchMode =
    raw === "phone" || raw === "email" || raw === "address" ? raw : "name";
  const g = (k: string) => p.get(k) ?? "";
  switch (mode) {
    case "name":
      return {
        mode, first: g("first"), last: g("last"), city: g("city"),
        state: g("state"), ageMin: g("ageMin"), ageMax: g("ageMax"),
      };
    case "phone": return { mode, phone: g("phone") };
    case "email": return { mode, email: g("email") };
    case "address": return { mode, line1: g("line1"), city: g("city"), state: g("state") };
  }
}

export function describeQuery(q: Query): string {
  switch (q.mode) {
    case "name": {
      const name = [q.first, q.last].filter(Boolean).join(" ") || "anyone";
      const where = [q.city, q.state].filter(Boolean).join(", ");
      const age = q.ageMin || q.ageMax ? ` · age ${q.ageMin || "0"}–${q.ageMax || "∞"}` : "";
      return where ? `${name} in ${where}${age}` : `${name}${age}`;
    }
    case "phone": return q.phone || "any phone";
    case "email": return q.email || "any email";
    case "address":
      return [q.line1, q.city, q.state].filter(Boolean).join(", ") || "any address";
  }
}

export const MODE_LABELS: Record<SearchMode, string> = {
  name: "Name",
  phone: "Phone",
  email: "Email",
  address: "Address",
};
