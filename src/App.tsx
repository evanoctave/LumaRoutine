import { HashRouter, NavLink, Route, Routes } from "react-router-dom";
import Starfield from "./components/Starfield";
import ThemeToggle from "./components/ThemeToggle";
import Now from "./pages/Now";
import Week from "./pages/Week";
import Routines from "./pages/Routines";
import Semesters from "./pages/Semesters";

const LINKS = [
  { to: "/", label: "⭐ Now" },
  { to: "/week", label: "🪐 Week" },
  { to: "/routines", label: "🌙 Routines" },
  { to: "/semesters", label: "🚀 Semesters" },
];

function GalaxyNav() {
  return (
    <nav className="hub">
      {LINKS.map((l) => (
        <NavLink key={l.to} to={l.to} end={l.to === "/"}>
          {l.label}
        </NavLink>
      ))}
      <ThemeToggle />
    </nav>
  );
}

export default function App() {
  return (
    <HashRouter>
      <Starfield />
      <div className="wrap">
        <GalaxyNav />
        <Routes>
          <Route path="/" element={<Now />} />
          <Route path="/week" element={<Week />} />
          <Route path="/routines" element={<Routines />} />
          <Route path="/semesters" element={<Semesters />} />
        </Routes>
      </div>
      <footer>
        <div className="stars">✦ ✧ ⭐ ✧ ✦</div>
        whatisevandoing.com — according to the schedule, at least.
        <div className="credits">
          📷 Space photography: NASA/ESA (public domain) · Lumas © Nintendo — personal-use placeholders, swap before publishing
        </div>
      </footer>
    </HashRouter>
  );
}
