/**
 * Single source of truth for nickname equivalence. The search engine uses it to
 * match "Bob" against "Robert", and the generator uses it to mint plausible
 * aliases — they must agree, or an alias could be unsearchable.
 */
export const NICK_PAIRS: readonly [string, string][] = [
  ["bob", "robert"], ["rob", "robert"], ["bill", "william"], ["will", "william"],
  ["rick", "richard"], ["dick", "richard"], ["jim", "james"], ["joe", "joseph"],
  ["mike", "michael"], ["chris", "christopher"], ["dan", "daniel"], ["matt", "matthew"],
  ["tony", "anthony"], ["tom", "thomas"], ["charlie", "charles"], ["steve", "steven"],
  ["andy", "andrew"], ["tim", "timothy"], ["jon", "jonathan"], ["nick", "nicholas"],
  ["zach", "zachary"], ["ben", "benjamin"], ["sam", "samuel"], ["greg", "gregory"],
  ["ken", "kenneth"], ["jeff", "jeffrey"], ["ed", "edward"], ["doug", "douglas"],
  ["larry", "lawrence"], ["gerry", "gerald"], ["ron", "ronald"], ["pete", "peter"],
  ["patty", "patricia"], ["pat", "patricia"], ["liz", "elizabeth"], ["beth", "elizabeth"],
  ["jen", "jennifer"], ["jenny", "jennifer"], ["kate", "katherine"], ["kathy", "katherine"],
  ["kim", "kimberly"], ["debbie", "deborah"], ["becky", "rebecca"], ["steph", "stephanie"],
  ["jackie", "jacqueline"], ["vicky", "victoria"], ["maggie", "margaret"], ["peg", "margaret"],
  ["sue", "susan"], ["barb", "barbara"], ["cindy", "cynthia"], ["abby", "abigail"],
  ["dani", "danielle"], ["cathy", "catherine"], ["chrissy", "christine"], ["sandy", "sandra"],
  ["terry", "teresa"], ["angie", "angela"], ["mandy", "amanda"], ["mel", "melissa"],
  ["nikki", "nicole"], ["sam", "samantha"], ["dot", "dorothy"], ["ruthie", "ruth"],
];

/** Canonical given name -> its most common short form. */
export const NICK_OF: Record<string, string> = (() => {
  const map: Record<string, string> = {};
  for (const [short, long] of NICK_PAIRS) {
    const proper = long[0].toUpperCase() + long.slice(1);
    if (!map[proper]) map[proper] = short[0].toUpperCase() + short.slice(1);
  }
  return map;
})();

export function nameEquivalent(a: string, b: string): boolean {
  if (a === b) return true;
  return NICK_PAIRS.some(
    ([short, long]) => (a === short && b === long) || (a === long && b === short),
  );
}
