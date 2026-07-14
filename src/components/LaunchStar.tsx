import { useEffect, useRef, useState } from "react";
import { centerOf, launchFlight } from "./LaunchFlight";

/** Original launch-star art: gold star, spinning swirl core. */
export function LaunchStarIcon() {
  return (
    <svg viewBox="0 0 100 100" aria-hidden="true">
      <g className="ls-body">
        <path
          d="M50 6 L60.5 36.5 L93 38.5 L67 58.5 L76 90 L50 71 L24 90 L33 58.5 L7 38.5 L39.5 36.5 Z"
          fill="#ffb36b" stroke="#ff8a3d" strokeWidth="3" strokeLinejoin="round"
        />
        <circle cx="50" cy="50" r="15.5" fill="#ffe9b0" stroke="#ff8a3d" strokeWidth="2.5" />
        <g className="ls-swirl">
          <path d="M50 39 A11 11 0 0 1 61 50" fill="none" stroke="#ff8a3d" strokeWidth="3.5" strokeLinecap="round" />
          <path d="M50 61 A11 11 0 0 1 39 50" fill="none" stroke="#ff8a3d" strokeWidth="3.5" strokeLinecap="round" />
        </g>
      </g>
    </svg>
  );
}

/** Fixed back-to-top button: riding it launches the star up and off-screen. */
export function LaunchTop() {
  const [show, setShow] = useState(false);
  const ref = useRef<HTMLButtonElement>(null);

  useEffect(() => {
    const onScroll = () => setShow(window.scrollY > 400);
    window.addEventListener("scroll", onScroll, { passive: true });
    return () => window.removeEventListener("scroll", onScroll);
  }, []);

  const launch = () => {
    const el = ref.current;
    launchFlight({
      from: el ? centerOf(el) : { x: window.innerWidth - 50, y: window.innerHeight - 50 },
      to: { x: window.innerWidth / 2, y: -90 },
      onMid: () => window.scrollTo({ top: 0, behavior: "smooth" }),
    });
  };

  return (
    <button
      ref={ref}
      className={`launch-top ${show ? "show" : ""}`}
      onClick={launch}
      aria-label="Launch back to top"
      title="Launch back to top"
    >
      <LaunchStarIcon />
    </button>
  );
}
