/* ============================================================
   WhatIsEvanDoing — schedule data (edit here, the site follows)
   Times are minutes from midnight (7:00 AM = 420).
   Days: 0=Sunday … 6=Saturday (matches Date.getDay()).
   ============================================================ */

export type Category =
  | "class" | "async" | "iw" | "gym" | "baseball" | "work"
  | "routine" | "meal" | "travel" | "free" | "sleep";

export interface CategoryMeta { label: string; color: string; emoji: string }

export interface Block {
  start: number;
  end: number;
  cat: Category;
  label: string;
  note?: string;
}

export interface GymDay {
  day: string; focus: string; vibe: string; when: string; why: string;
  exercises: [string, string][];
}

export interface Routine { title: string; subtitle: string; steps: [string, string][] }

export interface Semester {
  name: string; units: number; tag?: string; current?: boolean;
  courses: [string, string][];
}

/* Mario Galaxy palette — gold stars, ice blue, one warm accent,
   and quiet indigo neutrals so the loud colors stay meaningful. */
export const CATEGORIES: Record<Category, CategoryMeta> = {
  class: {label: "Class",color: "#6fa8ff",emoji: "📚"},
  async: {label: "Async Coursework",color: "#6fa8ff",emoji: "🎨"},
  iw: {label: "Independent Work",color: "#4fd8eb",emoji: "💻"},
  gym: {label: "Gym (PPL)",color: "#ff7a5c",emoji: "💪"},
  baseball: {label: "Baseball",color: "#7ed957",emoji: "⚾"},
  work: {label: "Work",color: "#b48cff",emoji: "💼"},
  routine: {label: "Routine",color: "#ffd94a",emoji: "🌟"},
  meal: {label: "Meals",color: "#8d93c8",emoji: "🍜"},
  travel: {label: "Travel / Buffer",color: "#656b9e",emoji: "🚗"},
  free: {label: "Free Time",color: "#8d93c8",emoji: "🎈"},
  sleep: {label: "Sleep",color: "#34315f",emoji: "😴"},
};

export const DAY_NAMES = ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"];

export const WEEK: Record<number, Block[]> = {
  1: [ // ---------- MONDAY ----------
    { start: 0, end: 420, cat: "sleep", label: "Sleep" },
    { start: 420, end: 450, cat: "routine", label: "Morning Routine", note: "Skin routine — see Routines page" },
    { start: 450, end: 480, cat: "meal", label: "Breakfast" },
    { start: 480, end: 570, cat: "iw", label: "LeetCode Practice" },
    { start: 570, end: 600, cat: "travel", label: "Travel to Campus" },
    { start: 600, end: 660, cat: "class", label: "PHYS 227 — KHS 199" },
    { start: 660, end: 750, cat: "iw", label: "Independent Work: Projects" },
    { start: 750, end: 780, cat: "meal", label: "Lunch" },
    { start: 780, end: 810, cat: "travel", label: "Travel to Class" },
    { start: 810, end: 870, cat: "class", label: "MATH 250B — MH 416" },
    { start: 870, end: 900, cat: "travel", label: "Travel to Lab" },
    { start: 900, end: 1080, cat: "class", label: "PHYS 227L Lab — MH 664" },
    { start: 1080, end: 1110, cat: "meal", label: "Dinner" },
    { start: 1110, end: 1140, cat: "travel", label: "Travel to Gym" },
    { start: 1140, end: 1200, cat: "gym", label: "Gym: PUSH Day", note: "Full session — no baseball today" },
    { start: 1200, end: 1230, cat: "routine", label: "Shower / Recover" },
    { start: 1230, end: 1290, cat: "iw", label: "Microcontroller Projects" },
    { start: 1290, end: 1320, cat: "async", label: "ART 101 / KORE 101 (async)" },
    { start: 1320, end: 1350, cat: "routine", label: "Nightly Routine" },
    { start: 1350, end: 1410, cat: "routine", label: "Wind Down", note: "No screens for the last 15 min" },
    { start: 1410, end: 1440, cat: "sleep", label: "Sleep", note: "Lights out ~11:30" },
  ],
  2: [ // ---------- TUESDAY (work 8–2) ----------
    { start: 0, end: 420, cat: "sleep", label: "Sleep" },
    { start: 420, end: 440, cat: "routine", label: "Morning Routine" },
    { start: 440, end: 465, cat: "meal", label: "Breakfast" },
    { start: 465, end: 480, cat: "travel", label: "Travel to Work" },
    { start: 480, end: 840, cat: "work", label: "Work", note: "8:00 AM – 2:00 PM · lunch on break" },
    { start: 840, end: 870, cat: "travel", label: "Travel to Field / Change" },
    { start: 870, end: 1020, cat: "baseball", label: "Baseball Practice", note: "Fixed 2:30–5:00" },
    { start: 1020, end: 1050, cat: "travel", label: "Travel / Change" },
    { start: 1050, end: 1080, cat: "free", label: "Snack / Recover" },
    { start: 1080, end: 1140, cat: "class", label: "CPSC 131 Discussion — E 202" },
    { start: 1140, end: 1185, cat: "meal", label: "Dinner" },
    { start: 1185, end: 1245, cat: "gym", label: "Gym: PULL Day (light)", note: "Moved to evening for work · keep volume low, practice already loaded the body" },
    { start: 1245, end: 1275, cat: "routine", label: "Shower / Recover" },
    { start: 1275, end: 1320, cat: "iw", label: "LeetCode (light)" },
    { start: 1320, end: 1365, cat: "routine", label: "Nightly Routine + arm/shoulder mobility", note: "Extra throwing-arm care after practice" },
    { start: 1365, end: 1410, cat: "routine", label: "Wind Down" },
    { start: 1410, end: 1440, cat: "sleep", label: "Sleep" },
  ],
  3: [ // ---------- WEDNESDAY ----------
    { start: 0, end: 420, cat: "sleep", label: "Sleep" },
    { start: 420, end: 450, cat: "routine", label: "Morning Routine" },
    { start: 450, end: 480, cat: "meal", label: "Breakfast" },
    { start: 480, end: 570, cat: "iw", label: "LeetCode Practice" },
    { start: 570, end: 600, cat: "travel", label: "Travel to Campus" },
    { start: 600, end: 660, cat: "class", label: "PHYS 227 — KHS 199" },
    { start: 660, end: 780, cat: "iw", label: "Independent Work: Projects" },
    { start: 780, end: 810, cat: "travel", label: "Travel to Class" },
    { start: 810, end: 870, cat: "class", label: "MATH 250B — MH 416" },
    { start: 870, end: 930, cat: "meal", label: "Lunch / Buffer" },
    { start: 930, end: 1020, cat: "gym", label: "Gym: LEGS Day", note: "No baseball — heaviest leg day of the week" },
    { start: 1020, end: 1050, cat: "routine", label: "Shower / Recover" },
    { start: 1050, end: 1080, cat: "travel", label: "Travel Home / Buffer" },
    { start: 1080, end: 1140, cat: "iw", label: "Microcontroller Projects" },
    { start: 1140, end: 1170, cat: "meal", label: "Dinner" },
    { start: 1170, end: 1230, cat: "async", label: "ART 101 / KORE 101 (async)" },
    { start: 1230, end: 1290, cat: "free", label: "Free" },
    { start: 1290, end: 1350, cat: "routine", label: "Nightly Routine" },
    { start: 1350, end: 1410, cat: "routine", label: "Wind Down" },
    { start: 1410, end: 1440, cat: "sleep", label: "Sleep" },
  ],
  4: [ // ---------- THURSDAY (work 8–2) ----------
    { start: 0, end: 420, cat: "sleep", label: "Sleep" },
    { start: 420, end: 440, cat: "routine", label: "Morning Routine" },
    { start: 440, end: 465, cat: "meal", label: "Breakfast" },
    { start: 465, end: 480, cat: "travel", label: "Travel to Work" },
    { start: 480, end: 840, cat: "work", label: "Work", note: "8:00 AM – 2:00 PM · lunch on break" },
    { start: 840, end: 870, cat: "travel", label: "Travel to Field / Change" },
    { start: 870, end: 1020, cat: "baseball", label: "Baseball Practice", note: "Fixed 2:30–5:00" },
    { start: 1020, end: 1050, cat: "travel", label: "Travel / Change" },
    { start: 1050, end: 1080, cat: "free", label: "Snack / Recover" },
    { start: 1080, end: 1140, cat: "class", label: "CPSC 131 Discussion — E 202" },
    { start: 1140, end: 1185, cat: "meal", label: "Dinner" },
    { start: 1185, end: 1245, cat: "gym", label: "Gym: PUSH Day (moderate)", note: "Moved to evening for work · moderate volume on practice days" },
    { start: 1245, end: 1275, cat: "routine", label: "Shower / Recover" },
    { start: 1275, end: 1320, cat: "iw", label: "LeetCode (light)" },
    { start: 1320, end: 1365, cat: "routine", label: "Nightly Routine + arm/shoulder mobility" },
    { start: 1365, end: 1410, cat: "routine", label: "Wind Down" },
    { start: 1410, end: 1440, cat: "sleep", label: "Sleep" },
  ],
  5: [ // ---------- FRIDAY (work 11–5) ----------
    { start: 0, end: 420, cat: "sleep", label: "Sleep" },
    { start: 420, end: 450, cat: "routine", label: "Morning Routine" },
    { start: 450, end: 480, cat: "meal", label: "Breakfast" },
    { start: 480, end: 570, cat: "iw", label: "LeetCode Practice" },
    { start: 570, end: 600, cat: "travel", label: "Travel to Campus" },
    { start: 600, end: 650, cat: "class", label: "PHYS 227 — KHS 199", note: "Class ends 10:50 — head straight to work" },
    { start: 650, end: 660, cat: "travel", label: "Dash to Work 💨", note: "Tight window!" },
    { start: 660, end: 1020, cat: "work", label: "Work", note: "11:00 AM – 5:00 PM" },
    { start: 1020, end: 1050, cat: "travel", label: "Travel to Gym" },
    { start: 1050, end: 1140, cat: "gym", label: "Gym: PULL Day", note: "Moved to evening for work — heaviest pull day" },
    { start: 1140, end: 1170, cat: "routine", label: "Shower / Recover" },
    { start: 1170, end: 1200, cat: "meal", label: "Dinner" },
    { start: 1200, end: 1290, cat: "free", label: "Free (social / errands)" },
    { start: 1290, end: 1350, cat: "routine", label: "Nightly Routine" },
    { start: 1350, end: 1410, cat: "routine", label: "Wind Down" },
    { start: 1410, end: 1440, cat: "sleep", label: "Sleep" },
  ],
  6: [ // ---------- SATURDAY ----------
    { start: 0, end: 420, cat: "sleep", label: "Sleep" },
    { start: 420, end: 450, cat: "routine", label: "Morning Routine" },
    { start: 450, end: 480, cat: "meal", label: "Breakfast" },
    { start: 480, end: 540, cat: "iw", label: "Independent Work: Projects" },
    { start: 540, end: 780, cat: "baseball", label: "Baseball Game Window", note: "Placeholder — swap in actual game times" },
    { start: 780, end: 840, cat: "meal", label: "Lunch" },
    { start: 840, end: 930, cat: "gym", label: "Gym: LEGS Day", note: "Placed after the morning game window" },
    { start: 930, end: 960, cat: "routine", label: "Shower / Recover" },
    { start: 960, end: 1080, cat: "iw", label: "LeetCode / Microcontroller" },
    { start: 1080, end: 1110, cat: "meal", label: "Dinner" },
    { start: 1110, end: 1260, cat: "free", label: "Free Evening", note: "Never baseball — house rule" },
    { start: 1260, end: 1320, cat: "async", label: "Async Catch-up / Weekly Planning" },
    { start: 1320, end: 1350, cat: "routine", label: "Nightly Routine" },
    { start: 1350, end: 1410, cat: "routine", label: "Wind Down" },
    { start: 1410, end: 1440, cat: "sleep", label: "Sleep" },
  ],
  0: [ // ---------- SUNDAY ----------
    { start: 0, end: 420, cat: "sleep", label: "Sleep" },
    { start: 420, end: 450, cat: "routine", label: "Morning Routine" },
    { start: 450, end: 510, cat: "meal", label: "Breakfast (slow one)" },
    { start: 510, end: 720, cat: "baseball", label: "Baseball Game Window", note: "Placeholder — swap in actual game times" },
    { start: 720, end: 780, cat: "meal", label: "Lunch" },
    { start: 780, end: 870, cat: "free", label: "Rest Day: Light Walk / Mobility", note: "No lifting — recovery for the week" },
    { start: 870, end: 1050, cat: "iw", label: "Projects / Platley (deep work)" },
    { start: 1050, end: 1080, cat: "meal", label: "Dinner" },
    { start: 1080, end: 1140, cat: "free", label: "Meal Prep / Laundry" },
    { start: 1140, end: 1200, cat: "iw", label: "LeetCode (light review)" },
    { start: 1200, end: 1260, cat: "free", label: "Free" },
    { start: 1260, end: 1305, cat: "routine", label: "Nightly Routine" },
    { start: 1305, end: 1380, cat: "routine", label: "Wind Down" },
    { start: 1380, end: 1440, cat: "sleep", label: "Sleep", note: "Early night — Monday launch ahead" },
  ],
};

export const GYM_PLAN: GymDay[] = [
  {
    "day": "Monday",
    "focus": "PUSH",
    "vibe": "Full send",
    "when": "7:00–8:00 PM",
    "why": "Full session — no baseball same day",
    "exercises": [
      [
        "Barbell Bench Press",
        "4×6-8"
      ],
      [
        "Overhead Press",
        "3×8"
      ],
      [
        "Incline DB Press",
        "3×10"
      ],
      [
        "Lateral Raises",
        "3×12-15"
      ],
      [
        "Weighted Dips",
        "3×AMRAP"
      ],
      [
        "Tricep Rope Pushdown",
        "3×12"
      ]
    ]
  },
  {
    "day": "Tuesday",
    "focus": "PULL (light)",
    "vibe": "Easy orbit",
    "when": "7:45–8:45 PM",
    "why": "Baseball practice same day — keep volume lower",
    "exercises": [
      [
        "Pull-ups",
        "3×AMRAP"
      ],
      [
        "Barbell Rows",
        "3×8-10"
      ],
      [
        "Lat Pulldown",
        "3×10"
      ],
      [
        "Face Pulls",
        "3×15"
      ],
      [
        "DB Curls",
        "3×10"
      ]
    ]
  },
  {
    "day": "Wednesday",
    "focus": "LEGS",
    "vibe": "Heaviest leg day",
    "when": "3:30–5:00 PM",
    "why": "No baseball — heaviest leg day of the week",
    "exercises": [
      [
        "Back Squat",
        "4×6-8"
      ],
      [
        "Romanian Deadlift",
        "3×8"
      ],
      [
        "Leg Press",
        "3×10"
      ],
      [
        "Seated Leg Curl",
        "3×12"
      ],
      [
        "Standing Calf Raise",
        "4×15"
      ],
      [
        "Core Circuit (planks/hangs)",
        "3 rounds"
      ]
    ]
  },
  {
    "day": "Thursday",
    "focus": "PUSH (moderate)",
    "vibe": "Steady cruise",
    "when": "7:45–8:45 PM",
    "why": "Baseball practice same day — moderate volume",
    "exercises": [
      [
        "Incline Barbell Press",
        "4×8"
      ],
      [
        "DB Shoulder Press",
        "3×10"
      ],
      [
        "Cable Fly",
        "3×12"
      ],
      [
        "Lateral Raise",
        "3×15"
      ],
      [
        "Bench Dips",
        "3×AMRAP"
      ]
    ]
  },
  {
    "day": "Friday",
    "focus": "PULL",
    "vibe": "Heaviest pull day",
    "when": "5:30–7:00 PM",
    "why": "No baseball — heaviest pull day of the week",
    "exercises": [
      [
        "Deadlift",
        "3×5"
      ],
      [
        "Chest-Supported Row",
        "3×10"
      ],
      [
        "Lat Pulldown",
        "3×10"
      ],
      [
        "Rear Delt Fly",
        "3×15"
      ],
      [
        "Barbell Curl",
        "3×10"
      ],
      [
        "Hammer Curl",
        "3×12"
      ]
    ]
  },
  {
    "day": "Saturday",
    "focus": "LEGS",
    "vibe": "Post-game grind",
    "when": "2:00–3:30 PM",
    "why": "Placed after the morning game window",
    "exercises": [
      [
        "Front Squat",
        "4×6"
      ],
      [
        "Walking Lunges",
        "3×12/leg"
      ],
      [
        "Leg Extension",
        "3×12"
      ],
      [
        "Lying Leg Curl",
        "3×12"
      ],
      [
        "Calf Raise",
        "4×15"
      ],
      [
        "Core Circuit",
        "3 rounds"
      ]
    ]
  },
  {
    "day": "Sunday",
    "focus": "REST",
    "vibe": "Recovery planet",
    "when": "—",
    "why": "Full rest — recovery for the week ahead",
    "exercises": [
      [
        "Light walk, foam rolling, easy mobility only",
        "no lifting"
      ]
    ]
  }
];

export const GYM_NOTES: string[] = [
  "Gym windows: Mon–Fri 7:00 AM–12:00 AM · Sat–Sun 7:00 AM–10:00 PM.",
  "Tue/Thu are intentionally lighter push/pull days — baseball practice (2:30–5:00) already loads the body. With work 8–2, those sessions now live in the evening.",
  "Progress weight or reps weekly (progressive overload). Swap exercises for equivalents your gym has."
];

export const MORNING_ROUTINE: Routine = {
  "title": "Morning Routine",
  "subtitle": "Skin / acne focus · ~15–20 min",
  "steps": [
    [
      "Rinse",
      "Lukewarm water only — hot water strips skin and worsens irritation."
    ],
    [
      "Cleanse",
      "Gentle cleanser with 2% salicylic acid or benzoyl peroxide. Fingertips only, 30–60 sec, no scrubbing or washcloths."
    ],
    [
      "Pat Dry",
      "Pat with a clean towel — don't rub."
    ],
    [
      "Spot Treat (if needed)",
      "Dab 2.5% benzoyl peroxide on active breakouts only."
    ],
    [
      "Moisturize",
      "Oil-free, non-comedogenic, lightweight moisturizer — even oily skin needs this."
    ],
    [
      "Protect",
      "Broad-spectrum SPF 30+, non-comedogenic. Non-negotiable — acne treatments increase sun sensitivity."
    ]
  ]
};

export const NIGHTLY_ROUTINE: Routine = {
  "title": "Nightly Routine",
  "subtitle": "Skin + mobility/yoga · ~25–30 min",
  "steps": [
    [
      "Cleanse",
      "Remove sweat/sunscreen/dirt from the day. Double cleanse (oil cleanser or micellar water, then gentle cleanser) on gym/practice days."
    ],
    [
      "Treat — alternate nights",
      "Mon/Wed/Fri: pea-sized adapalene 0.1% (OTC retinoid), thin layer, avoid eyes/mouth. Tue/Thu/Sat/Sun: benzoyl peroxide or salicylic acid — or skip actives if skin feels irritated."
    ],
    [
      "Moisturize",
      "Richer night moisturizer / ceramide cream to offset dryness from the retinoid."
    ],
    [
      "Mobility Flow (10–15 min)",
      "Cat-Cow ×10 → Child's Pose 60s → Downward Dog 60s → Hip Flexor Lunge 45s/side → Hamstring Stretch 45s/side → Thoracic Rotation 10/side → Shoulder Circles + Cross-Body Stretch 45s/side (throwing-arm care) → Pigeon Pose 45s/side."
    ],
    [
      "Wind Down",
      "Dim lights, no screens for the last 15 min. Lights out by ~11:30 PM to protect the 7:00 AM wake-up."
    ]
  ]
};

export const SEMESTERS: Semester[] = [
  {
    "name": "Fall 2026",
    "units": 17,
    "tag": "You are here",
    "current": true,
    "courses": [
      [
        "ART 101",
        "Introduction to Art (Gen Ed)"
      ],
      [
        "CPSC 131",
        "Data Structures"
      ],
      [
        "KORE 101",
        "Fundamental Korean A (Gen Ed)"
      ],
      [
        "MATH 250B",
        "Intro Linear Algebra & Diff Eq"
      ],
      [
        "PHYS 227 / 227L",
        "Fundamental Physics III + Lab"
      ]
    ]
  },
  {
    "name": "Spring 2027",
    "units": 18,
    "courses": [
      [
        "EGEC 281",
        "Design w/ VHDL (2 units)"
      ],
      [
        "EGEC 203 / 203L",
        "Circuits + Lab (4 units)"
      ],
      [
        "EGEC 280",
        "Microcontrollers (3 units)"
      ],
      [
        "MATH 170A",
        "Math Structures I (3 units)"
      ],
      [
        "EGEC 323",
        "Intro to Probability (3 units)"
      ],
      [
        "Gen Ed elective",
        "3 units"
      ]
    ]
  },
  {
    "name": "Fall 2027",
    "units": 17,
    "courses": [
      [
        "EGEC 303 / 303L",
        "Electronics + Lab (4 units) — needs Circuits"
      ],
      [
        "EGEC 401",
        "Engineering Economics (3 units)"
      ],
      [
        "EGEC 371",
        "Modelling & Simulation (3 units)"
      ],
      [
        "EGEC 381",
        "Computer Organization (4 units)"
      ],
      [
        "EGEC 451",
        "RTOS (3 units)"
      ]
    ]
  },
  {
    "name": "Spring 2028",
    "units": 16,
    "courses": [
      [
        "EGEC 441",
        "Advanced Electronics (4 units) — Writing Req."
      ],
      [
        "EGEC 450",
        "Embedded Processors (4 units)"
      ],
      [
        "EGEC 470",
        "Senior Project I (2 units) — Writing Req."
      ],
      [
        "EGEC 446",
        "Design w/ Verilog (3 units)"
      ],
      [
        "Tech Elective",
        "3 units"
      ]
    ]
  },
  {
    "name": "Fall 2028",
    "units": 14,
    "tag": "Final semester 🎓",
    "courses": [
      [
        "Tech Elective",
        "3 units"
      ],
      [
        "Tech Elective",
        "3 units"
      ],
      [
        "EGEC 471",
        "Senior Project II (2 units) — Writing Req."
      ],
      [
        "Gen Ed elective",
        "3 units"
      ],
      [
        "Gen Ed elective",
        "3 units"
      ]
    ]
  }
];

export const SEMESTER_NOTES: string[] = [
  "Completed / in progress: MATH 150A, 150B, 250A, 250B · CPSC 120A/L, 121A/L, 131 · PHYS 225/L, 226/L, 227/L · ENGL 101 · EGEC 180 · ~4 of 7 Gen Ed courses.",
  "65 units remaining across Spring '27–Fall '28 — averaging 16.25 units/semester, all under the 18-unit cap.",
  "Sequencing respects prerequisites (Circuits → Electronics, Microcontrollers/RTOS → Embedded Processors). Verify against DegreeWorks / your advisor before registering."
];

/* Estimated end of Fall 2028 — confirm with DegreeWorks / advisor. */
export const GRADUATION_ESTIMATE = new Date("2028-12-15T00:00:00");
export const UNIT_CAP = 18;
