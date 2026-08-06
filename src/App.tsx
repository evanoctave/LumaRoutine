import { NavLink, Outlet, Link } from "react-router-dom";

export default function App() {
  return (
    <div className="app">
      <div className="demo-banner">
        <strong>Two halves.</strong> The people search runs on a synthetic dataset generated
        locally — nothing in it describes a real individual. <Link to="/exposure">My exposure</Link>{" "}
        works on your own real details, to show what others can find about you.
      </div>

      <header className="topbar">
        <Link className="brand" to="/">
          <span className="brand__mark" aria-hidden="true">VT</span>
          <span className="brand__text">
            Veritrace
            <small>public records search</small>
          </span>
        </Link>
        <nav className="topnav">
          <NavLink to="/" end>Search</NavLink>
          <NavLink to="/exposure">My exposure</NavLink>
          <NavLink to="/saved">Saved</NavLink>
          <NavLink to="/about">How it works</NavLink>
        </nav>
      </header>

      <main className="main">
        <Outlet />
      </main>

      <footer className="footer">
        <div className="footer__cols">
          <div>
            <h4>Veritrace</h4>
            <p>
              A people-search interface built on a locally generated dataset. No network calls,
              no third-party data brokers, no real records.
            </p>
          </div>
          <div>
            <h4>Not a consumer report</h4>
            <p>
              A tool like this is not a consumer reporting agency under the FCRA. Real records
              must never be used to decide eligibility for employment, housing, credit, or
              insurance.
            </p>
          </div>
          <div>
            <h4>Links</h4>
            <ul>
              <li><Link to="/about">How matching works</Link></li>
              <li><Link to="/saved">Saved reports</Link></li>
            </ul>
          </div>
        </div>
        <p className="footer__legal">
          Built as a demonstration project. Synthetic data only — every phone number uses the
          reserved 555-01xx fictional block.
        </p>
      </footer>
    </div>
  );
}
