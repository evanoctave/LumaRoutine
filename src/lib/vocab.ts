/**
 * Word lists used to synthesize records. Everything the app displays is built
 * from these, so no real person's data is ever involved.
 */

export const MALE_FIRST = [
  "James", "Robert", "Michael", "David", "William", "Richard", "Joseph", "Thomas",
  "Charles", "Christopher", "Daniel", "Matthew", "Anthony", "Mark", "Donald",
  "Steven", "Andrew", "Paul", "Joshua", "Kenneth", "Kevin", "Brian", "George",
  "Timothy", "Ronald", "Jason", "Edward", "Jeffrey", "Ryan", "Jacob", "Gary",
  "Nicholas", "Eric", "Jonathan", "Stephen", "Larry", "Justin", "Scott", "Brandon",
  "Benjamin", "Samuel", "Gregory", "Alexander", "Patrick", "Frank", "Raymond",
  "Jack", "Dennis", "Jerry", "Tyler", "Aaron", "Jose", "Adam", "Nathan", "Henry",
  "Zachary", "Douglas", "Peter", "Kyle", "Noah", "Ethan", "Jeremy", "Walter",
  "Christian", "Keith", "Roger", "Terry", "Austin", "Sean", "Gerald", "Carl",
  "Harold", "Dylan", "Arthur", "Lawrence", "Jordan", "Jesse", "Bryan", "Billy",
  "Bruce", "Gabriel", "Joe", "Logan", "Alan", "Juan", "Elijah", "Willie",
];

export const FEMALE_FIRST = [
  "Mary", "Patricia", "Jennifer", "Linda", "Elizabeth", "Barbara", "Susan",
  "Jessica", "Sarah", "Karen", "Lisa", "Nancy", "Betty", "Margaret", "Sandra",
  "Ashley", "Kimberly", "Emily", "Donna", "Michelle", "Carol", "Amanda",
  "Dorothy", "Melissa", "Deborah", "Stephanie", "Rebecca", "Sharon", "Laura",
  "Cynthia", "Amy", "Kathleen", "Angela", "Shirley", "Brenda", "Emma", "Anna",
  "Pamela", "Nicole", "Samantha", "Katherine", "Christine", "Helen", "Debra",
  "Rachel", "Carolyn", "Janet", "Maria", "Catherine", "Heather", "Diane",
  "Olivia", "Julie", "Joyce", "Victoria", "Ruth", "Virginia", "Lauren", "Kelly",
  "Christina", "Joan", "Evelyn", "Judith", "Andrea", "Hannah", "Megan", "Cheryl",
  "Jacqueline", "Martha", "Madison", "Teresa", "Gloria", "Sara", "Janice",
  "Ann", "Kathryn", "Abigail", "Sophia", "Frances", "Jean", "Alice", "Judy",
  "Isabella", "Julia", "Grace", "Amber", "Denise", "Danielle", "Marilyn",
];

export const SURNAMES = [
  "Smith", "Johnson", "Williams", "Brown", "Jones", "Garcia", "Miller", "Davis",
  "Rodriguez", "Martinez", "Hernandez", "Lopez", "Gonzalez", "Wilson", "Anderson",
  "Thomas", "Taylor", "Moore", "Jackson", "Martin", "Lee", "Perez", "Thompson",
  "White", "Harris", "Sanchez", "Clark", "Ramirez", "Lewis", "Robinson", "Walker",
  "Young", "Allen", "King", "Wright", "Scott", "Torres", "Nguyen", "Hill",
  "Flores", "Green", "Adams", "Nelson", "Baker", "Hall", "Rivera", "Campbell",
  "Mitchell", "Carter", "Roberts", "Gomez", "Phillips", "Evans", "Turner",
  "Diaz", "Parker", "Cruz", "Edwards", "Collins", "Reyes", "Stewart", "Morris",
  "Morales", "Murphy", "Cook", "Rogers", "Gutierrez", "Ortiz", "Morgan", "Cooper",
  "Peterson", "Bailey", "Reed", "Kelly", "Howard", "Ramos", "Kim", "Cox",
  "Ward", "Richardson", "Watson", "Brooks", "Chavez", "Wood", "James", "Bennett",
  "Gray", "Mendoza", "Ruiz", "Hughes", "Price", "Alvarez", "Castillo", "Sanders",
  "Patel", "Myers", "Long", "Ross", "Foster", "Jimenez", "Powell", "Jenkins",
  "Perry", "Russell", "Sullivan", "Bell", "Coleman", "Butler", "Henderson",
  "Barnes", "Gonzales", "Fisher", "Vasquez", "Simmons", "Romero", "Jordan",
];

export const MIDDLE_INITIALS = "ABCDEFGHJKLMNPRSTVW".split("");

export interface CityDef {
  city: string;
  state: string;
  county: string;
  zips: string[];
  areaCodes: string[];
}

export const CITIES: CityDef[] = [
  { city: "Phoenix", state: "AZ", county: "Maricopa", zips: ["85003", "85015", "85032", "85048"], areaCodes: ["602", "480"] },
  { city: "Tucson", state: "AZ", county: "Pima", zips: ["85701", "85712", "85745"], areaCodes: ["520"] },
  { city: "San Diego", state: "CA", county: "San Diego", zips: ["92101", "92109", "92126"], areaCodes: ["619", "858"] },
  { city: "Sacramento", state: "CA", county: "Sacramento", zips: ["95814", "95823", "95833"], areaCodes: ["916"] },
  { city: "Fresno", state: "CA", county: "Fresno", zips: ["93701", "93720", "93727"], areaCodes: ["559"] },
  { city: "Long Beach", state: "CA", county: "Los Angeles", zips: ["90802", "90813", "90815"], areaCodes: ["562"] },
  { city: "Denver", state: "CO", county: "Denver", zips: ["80202", "80211", "80224"], areaCodes: ["303", "720"] },
  { city: "Colorado Springs", state: "CO", county: "El Paso", zips: ["80903", "80918", "80920"], areaCodes: ["719"] },
  { city: "Jacksonville", state: "FL", county: "Duval", zips: ["32202", "32210", "32256"], areaCodes: ["904"] },
  { city: "Tampa", state: "FL", county: "Hillsborough", zips: ["33602", "33610", "33647"], areaCodes: ["813"] },
  { city: "Orlando", state: "FL", county: "Orange", zips: ["32801", "32809", "32828"], areaCodes: ["407", "321"] },
  { city: "Atlanta", state: "GA", county: "Fulton", zips: ["30303", "30312", "30328"], areaCodes: ["404", "470"] },
  { city: "Savannah", state: "GA", county: "Chatham", zips: ["31401", "31404", "31419"], areaCodes: ["912"] },
  { city: "Chicago", state: "IL", county: "Cook", zips: ["60601", "60614", "60629", "60647"], areaCodes: ["312", "773"] },
  { city: "Indianapolis", state: "IN", county: "Marion", zips: ["46202", "46220", "46237"], areaCodes: ["317"] },
  { city: "Wichita", state: "KS", county: "Sedgwick", zips: ["67202", "67212", "67226"], areaCodes: ["316"] },
  { city: "Louisville", state: "KY", county: "Jefferson", zips: ["40202", "40214", "40245"], areaCodes: ["502"] },
  { city: "New Orleans", state: "LA", county: "Orleans", zips: ["70112", "70119", "70131"], areaCodes: ["504"] },
  { city: "Baltimore", state: "MD", county: "Baltimore City", zips: ["21201", "21218", "21230"], areaCodes: ["410", "443"] },
  { city: "Detroit", state: "MI", county: "Wayne", zips: ["48201", "48214", "48235"], areaCodes: ["313"] },
  { city: "Minneapolis", state: "MN", county: "Hennepin", zips: ["55401", "55408", "55417"], areaCodes: ["612"] },
  { city: "Kansas City", state: "MO", county: "Jackson", zips: ["64106", "64114", "64131"], areaCodes: ["816"] },
  { city: "St. Louis", state: "MO", county: "St. Louis City", zips: ["63101", "63109", "63118"], areaCodes: ["314"] },
  { city: "Omaha", state: "NE", county: "Douglas", zips: ["68102", "68114", "68134"], areaCodes: ["402"] },
  { city: "Las Vegas", state: "NV", county: "Clark", zips: ["89101", "89117", "89144"], areaCodes: ["702"] },
  { city: "Albuquerque", state: "NM", county: "Bernalillo", zips: ["87102", "87110", "87120"], areaCodes: ["505"] },
  { city: "Buffalo", state: "NY", county: "Erie", zips: ["14201", "14213", "14220"], areaCodes: ["716"] },
  { city: "Charlotte", state: "NC", county: "Mecklenburg", zips: ["28202", "28209", "28269"], areaCodes: ["704", "980"] },
  { city: "Raleigh", state: "NC", county: "Wake", zips: ["27601", "27607", "27615"], areaCodes: ["919"] },
  { city: "Columbus", state: "OH", county: "Franklin", zips: ["43206", "43214", "43229"], areaCodes: ["614"] },
  { city: "Cleveland", state: "OH", county: "Cuyahoga", zips: ["44102", "44113", "44120"], areaCodes: ["216"] },
  { city: "Oklahoma City", state: "OK", county: "Oklahoma", zips: ["73102", "73112", "73134"], areaCodes: ["405"] },
  { city: "Portland", state: "OR", county: "Multnomah", zips: ["97201", "97214", "97229"], areaCodes: ["503", "971"] },
  { city: "Philadelphia", state: "PA", county: "Philadelphia", zips: ["19102", "19125", "19148"], areaCodes: ["215", "267"] },
  { city: "Pittsburgh", state: "PA", county: "Allegheny", zips: ["15201", "15213", "15232"], areaCodes: ["412"] },
  { city: "Nashville", state: "TN", county: "Davidson", zips: ["37203", "37211", "37221"], areaCodes: ["615"] },
  { city: "Memphis", state: "TN", county: "Shelby", zips: ["38103", "38111", "38134"], areaCodes: ["901"] },
  { city: "Houston", state: "TX", county: "Harris", zips: ["77002", "77019", "77056", "77084"], areaCodes: ["713", "832"] },
  { city: "San Antonio", state: "TX", county: "Bexar", zips: ["78205", "78212", "78249"], areaCodes: ["210"] },
  { city: "Dallas", state: "TX", county: "Dallas", zips: ["75201", "75214", "75230"], areaCodes: ["214", "972"] },
  { city: "Austin", state: "TX", county: "Travis", zips: ["78701", "78704", "78745"], areaCodes: ["512"] },
  { city: "Fort Worth", state: "TX", county: "Tarrant", zips: ["76102", "76109", "76116"], areaCodes: ["817"] },
  { city: "Salt Lake City", state: "UT", county: "Salt Lake", zips: ["84101", "84105", "84121"], areaCodes: ["801"] },
  { city: "Richmond", state: "VA", county: "Richmond City", zips: ["23219", "23225", "23230"], areaCodes: ["804"] },
  { city: "Virginia Beach", state: "VA", county: "Virginia Beach", zips: ["23451", "23462", "23464"], areaCodes: ["757"] },
  { city: "Seattle", state: "WA", county: "King", zips: ["98101", "98115", "98122"], areaCodes: ["206"] },
  { city: "Spokane", state: "WA", county: "Spokane", zips: ["99201", "99205", "99223"], areaCodes: ["509"] },
  { city: "Milwaukee", state: "WI", county: "Milwaukee", zips: ["53202", "53211", "53215"], areaCodes: ["414"] },
];

export const STREET_NAMES = [
  "Oak", "Maple", "Cedar", "Pine", "Elm", "Walnut", "Chestnut", "Spruce",
  "Willow", "Birch", "Ash", "Poplar", "Sycamore", "Laurel", "Magnolia",
  "Washington", "Lincoln", "Jefferson", "Madison", "Jackson", "Franklin",
  "Adams", "Monroe", "Grant", "Sherman", "Highland", "Ridgeway", "Fairview",
  "Meadow", "Sunset", "Lakeview", "Riverside", "Parkside", "Hillcrest",
  "Brookside", "Woodland", "Orchard", "Prospect", "Summit", "Belmont",
  "Clover", "Dogwood", "Juniper", "Sequoia", "Aspen", "Hawthorn",
];

export const STREET_TYPES = ["St", "Ave", "Rd", "Dr", "Ln", "Ct", "Blvd", "Way", "Pl", "Ter", "Cir"];

export const UNIT_TYPES = ["Apt", "Unit", "Ste", "#"];

export const CARRIERS = [
  "Verizon Wireless", "AT&T Mobility", "T-Mobile USA", "Sprint Spectrum",
  "US Cellular", "Metro by T-Mobile", "Cricket Wireless", "Comcast Phone",
  "CenturyLink", "Spectrum Voice", "Bandwidth.com", "Twilio",
];

export const EMAIL_DOMAINS = [
  "mailhaven.com", "quicknote.net", "brightbox.org", "postfold.com",
  "lumamail.com", "cedarpost.net", "swiftbox.co", "northmail.com",
];

export const JOB_TITLES = [
  "Operations Manager", "Registered Nurse", "Software Engineer", "Sales Associate",
  "Account Executive", "Warehouse Supervisor", "Elementary Teacher", "Line Cook",
  "Dental Hygienist", "Truck Driver", "Bookkeeper", "HVAC Technician",
  "Marketing Coordinator", "Paralegal", "Insurance Adjuster", "Store Manager",
  "Electrician", "Physical Therapist", "Loan Officer", "Property Manager",
  "Machine Operator", "Security Officer", "Graphic Designer", "Pharmacy Technician",
  "Field Inspector", "Customer Support Lead", "Plumber", "Data Analyst",
  "Construction Foreman", "Medical Assistant", "Barber", "Landscape Designer",
];

export const EMPLOYERS = [
  "Ridgeline Logistics", "Sunbelt Health Partners", "Bramble & Co.",
  "Northgate Manufacturing", "Cobalt Systems", "Harbor Point Retail",
  "Pinewood School District", "Ferro Construction", "Clearwater Dental Group",
  "Vantage Insurance", "Ironmark Industrial", "Summit Financial",
  "Greenfield Grocers", "Lantern Software", "Copperline Utilities",
  "Wellspring Clinics", "Rockford Freight", "Tidewater Marine Services",
  "Bluestem Agriculture", "Meridian Staffing", "Halcyon Media",
];

export const UNIVERSITIES = [
  "State University", "Northern Tech Institute", "Riverbend College",
  "Central Community College", "Lakeside University", "Fairmount College",
  "Piedmont State", "Cascade Technical Institute", "Grandview University",
];

export const HIGH_SCHOOLS = [
  "Central High School", "Lincoln High School", "Roosevelt High School",
  "Eastview High School", "Northside High School", "Valley High School",
  "Ridgemont High School", "Oakwood High School",
];

export const CHARGES_MISDEMEANOR = [
  "Driving under the influence",
  "Petty theft",
  "Disorderly conduct",
  "Simple assault",
  "Criminal trespass",
  "Possession of a controlled substance",
  "Reckless driving",
  "Vandalism under $500",
  "Public intoxication",
  "Driving with a suspended license",
];

export const CHARGES_FELONY = [
  "Grand theft",
  "Burglary in the second degree",
  "Aggravated assault",
  "Forgery",
  "Possession with intent to distribute",
  "Motor vehicle theft",
  "Identity fraud",
];

export const CHARGES_TRAFFIC = [
  "Speeding 15 over limit",
  "Failure to yield",
  "Running a red light",
  "Improper lane change",
  "No proof of insurance",
  "Expired registration",
  "Failure to stop at a stop sign",
];

export const CHARGES_CIVIL = [
  "Breach of contract",
  "Small claims — unpaid rent",
  "Landlord/tenant eviction",
  "Collections action",
  "Property damage claim",
];

export const LICENSE_KINDS = [
  "Real Estate Salesperson", "Registered Nurse", "Cosmetology",
  "Commercial Driver (CDL)", "Contractor — General", "Insurance Producer",
  "Notary Public", "Pilot — Private", "Concealed Carry Permit",
  "Pharmacy Technician", "Massage Therapist", "Electrician — Journeyman",
];

export const NETWORKS = [
  { network: "LinkedIn", base: "linkedin.com/in/" },
  { network: "Instagram", base: "instagram.com/" },
  { network: "X", base: "x.com/" },
  { network: "Facebook", base: "facebook.com/" },
  { network: "Pinterest", base: "pinterest.com/" },
  { network: "Reddit", base: "reddit.com/user/" },
  { network: "GitHub", base: "github.com/" },
  { network: "TikTok", base: "tiktok.com/@" },
];
