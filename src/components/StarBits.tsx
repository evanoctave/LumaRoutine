import { useEffect } from "react";

const CANDY = ["#ffd029", "#ff8a3d", "#59c2ff", "#ff8ac2", "#7ed957"];

const BIT_SVG = (c: string) =>
  `<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 2.2 L14.6 8.6 L21.4 9.2 L16.2 13.6 L17.9 20.4 L12 16.6 L6.1 20.4 L7.8 13.6 L2.6 9.2 L9.4 8.6 Z" fill="${c}" stroke="#0a0a0a" stroke-width="1.4" stroke-linejoin="round"/></svg>`;

/** Click anywhere → a little burst of star bits, like pointing at the screen in SMG2. */
export default function StarBits() {
  useEffect(() => {
    if (window.matchMedia("(prefers-reduced-motion: reduce)").matches) return;

    const onDown = (e: PointerEvent) => {
      for (let i = 0; i < 6; i++) {
        const bit = document.createElement("div");
        bit.className = "starbit";
        bit.innerHTML = BIT_SVG(CANDY[Math.floor(Math.random() * CANDY.length)]);
        const ang = (i / 6) * Math.PI * 2 + Math.random() * 0.9;
        const dist = 26 + Math.random() * 34;
        bit.style.left = `${e.clientX}px`;
        bit.style.top = `${e.clientY}px`;
        bit.style.setProperty("--dx", `${Math.cos(ang) * dist}px`);
        bit.style.setProperty("--dy", `${Math.sin(ang) * dist}px`);
        bit.addEventListener("animationend", () => bit.remove());
        document.body.appendChild(bit);
      }
    };

    window.addEventListener("pointerdown", onDown);
    return () => window.removeEventListener("pointerdown", onDown);
  }, []);

  return null;
}
