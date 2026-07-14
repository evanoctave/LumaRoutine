import type { MouseEvent } from "react";
import { HashRouter, NavLink, Route, Routes, useNavigate } from "react-router-dom";
import Starfield from "./components/Starfield";
import { LaunchTop } from "./components/LaunchStar";
import LaunchOverlay, { centerOf, launchFlight } from "./components/LaunchFlight";
import StarBits from "./components/StarBits";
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

/** Every dome is a galaxy — changing pages rides a launch star. */
function GalaxyNav() {
  const navigate = useNavigate();

  const go = (e: MouseEvent<HTMLAnchorElement>, path: string) => {
    e.preventDefault();
    launchFlight({
      from: centerOf(e.currentTarget),
      onMid: () => {
        navigate(path);
        window.scrollTo({ top: 0 });
      },
    });
  };

  return (
    <nav className="hub">
      {LINKS.map((l) => (
        <NavLink key={l.to} to={l.to} end={l.to === "/"} onClick={(e) => go(e, l.to)}>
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
      <StarBits />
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
      <LaunchTop />
      <LaunchOverlay />
    </HashRouter>
  );
}
