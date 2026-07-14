import { useEffect, useRef } from "react";

/**
 * The Launch Star flight — SMG2 style. Call launchFlight() from anywhere:
 * the star winds up spinning at `from`, then flies a bezier arc to `to`
 * (or off the top of the screen), trailing star bits. `onMid` fires
 * mid-flight — the right moment to swap the page or scroll.
 */
export interface FlightOpts {
  from: { x: number; y: number };
  to?: { x: number; y: number };
  onMid?: () => void;
}

let fire: ((o: FlightOpts) => void) | null = null;

export function launchFlight(o: FlightOpts) {
  if (fire) fire(o);
  else o.onMid?.();
}

/** Center-of-element helper for click handlers. */
export function centerOf(el: Element): { x: number; y: number } {
  const r = el.getBoundingClientRect();
  return { x: r.left + r.width / 2, y: r.top + r.height / 2 };
}

const CANDY = ["#ffd029", "#ff8a3d", "#59c2ff", "#ff8ac2", "#7ed957"];

const STAR_SVG = `<svg viewBox="0 0 100 100" aria-hidden="true">
  <path d="M50 6 L60.5 36.5 L93 38.5 L67 58.5 L76 90 L50 71 L24 90 L33 58.5 L7 38.5 L39.5 36.5 Z"
    fill="#ffb36b" stroke="#ff8a3d" stroke-width="3" stroke-linejoin="round"/>
  <circle cx="50" cy="50" r="15.5" fill="#ffe9b0" stroke="#ff8a3d" stroke-width="2.5"/>
  <path d="M50 39 A11 11 0 0 1 61 50" fill="none" stroke="#ff8a3d" stroke-width="3.5" stroke-linecap="round"/>
  <path d="M50 61 A11 11 0 0 1 39 50" fill="none" stroke="#ff8a3d" stroke-width="3.5" stroke-linecap="round"/>
</svg>`;

const BIT_SVG = (c: string) =>
  `<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 2.2 L14.6 8.6 L21.4 9.2 L16.2 13.6 L17.9 20.4 L12 16.6 L6.1 20.4 L7.8 13.6 L2.6 9.2 L9.4 8.6 Z" fill="${c}" stroke="#0a0a0a" stroke-width="1.4" stroke-linejoin="round"/></svg>`;

function spawnSpark(host: HTMLElement, x: number, y: number) {
  const s = document.createElement("div");
  s.className = "flight-spark";
  s.innerHTML = BIT_SVG(CANDY[Math.floor(Math.random() * CANDY.length)]);
  const ang = Math.random() * Math.PI * 2;
  const dist = 24 + Math.random() * 42;
  s.style.setProperty("--x", `${x - 6}px`);
  s.style.setProperty("--y", `${y - 6}px`);
  s.style.setProperty("--dx", `${Math.cos(ang) * dist}px`);
  s.style.setProperty("--dy", `${Math.sin(ang) * dist}px`);
  s.addEventListener("animationend", () => s.remove());
  host.appendChild(s);
}

const WIND = 380; // spin-up at the star, ms
const FLY = 900; // flight along the arc, ms

export default function LaunchOverlay() {
  const layer = useRef<HTMLDivElement>(null);

  useEffect(() => {
    const reduced = window.matchMedia("(prefers-reduced-motion: reduce)").matches;

    fire = ({ from, to, onMid }) => {
      const host = layer.current;
      if (reduced || !host) {
        onMid?.();
        return;
      }
      const end = to ?? { x: window.innerWidth * 0.82, y: -90 };
      // Arc control point: above both endpoints, bowed sideways.
      const cx = (from.x + end.x) / 2 + (end.x > from.x ? -1 : 1) * 130;
      const cy = Math.min(from.y, end.y) - 170;

      const star = document.createElement("div");
      star.className = "flight-star";
      star.innerHTML = STAR_SVG;
      host.appendChild(star);

      const t0 = performance.now();
      let midFired = false;
      let tick = 0;

      const step = (t: number) => {
        const el = t - t0;
        if (el < WIND) {
          // Wind-up: spin and swell in place, like getting pulled into the star.
          const p = el / WIND;
          star.style.transform = `translate(${from.x - 32}px, ${from.y - 32}px) scale(${1 + p * 0.5}) rotate(${p * 540}deg)`;
        } else if (el < WIND + FLY) {
          const p = (el - WIND) / FLY;
          const e = p * p * (3 - 2 * p); // smoothstep — slow fling, fast exit
          const x = (1 - e) * (1 - e) * from.x + 2 * (1 - e) * e * cx + e * e * end.x;
          const y = (1 - e) * (1 - e) * from.y + 2 * (1 - e) * e * cy + e * e * end.y;
          star.style.transform = `translate(${x - 32}px, ${y - 32}px) scale(${1.5 - p * 0.7}) rotate(${540 + p * 900}deg)`;
          if (!midFired && p > 0.45) {
            midFired = true;
            onMid?.();
          }
          if (++tick % 2 === 0) spawnSpark(host, x, y);
        } else {
          star.remove();
          if (!midFired) onMid?.();
          return;
        }
        requestAnimationFrame(step);
      };
      requestAnimationFrame(step);
    };

    return () => {
      fire = null;
    };
  }, []);

  return <div id="flight-layer" ref={layer} aria-hidden="true" />;
}
