import { HashRouter, NavLink, Route, Routes } from "react-router-dom";
import Starfield from "./components/Starfield";
import { LaunchTop } from "./components/LaunchStar";
import Now from "./pages/Now";
import Week from "./pages/Week";
import Routines from "./pages/Routines";
import Semesters from "./pages/Semesters";

export default function App() {
  return (
    <HashRouter>
      <Starfield />
      <div className="wrap">
        <nav className="hub">
          <NavLink to="/" end>⭐ Now</NavLink>
          <NavLink to="/week">🪐 Week</NavLink>
          <NavLink to="/routines">🌙 Routines</NavLink>
          <NavLink to="/semesters">🚀 Semesters</NavLink>
        </nav>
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
    </HashRouter>
  );
}
