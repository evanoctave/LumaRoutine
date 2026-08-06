import { Link } from "react-router-dom";

export default function NotFound() {
  return (
    <div className="empty">
      <h1>No such record.</h1>
      <p>
        That report id isn't in the dataset. Records are regenerated from a fixed seed, so ids
        are stable — but a link from an older build may not resolve.
      </p>
      <Link className="btn btn--primary" to="/">Start a new search</Link>
    </div>
  );
}
