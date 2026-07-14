import { useEffect, useRef } from "react";

interface Star { x: number; y: number; r: number; depth: number; tw: number; tws: number; tint: string }

/* Mostly white stars, some gold, and a scattering of candy star-bit colors. */
const TINTS = ["255,138,194", "126,217,87", "89,194,255", "199,125,255"];
function pickTint(): string {
  const roll = Math.random();
  if (roll < 0.08) return "255,217,74"; // star gold
  if (roll < 0.16) return TINTS[Math.floor(Math.random() * TINTS.length)];
  return "220,228,255";
}
interface Comet { x: number; y: number; vx: number; vy: number; life: number; max: number }

/** Canvas starfield with twinkle, mouse parallax, and comets. */
export default function Starfield() {
  const ref = useRef<HTMLCanvasElement>(null);

  useEffect(() => {
    const canvas = ref.current;
    if (!canvas) return;
    const ctx = canvas.getContext("2d");
    if (!ctx) return;
    const reduced = window.matchMedia("(prefers-reduced-motion: reduce)").matches;

    let W = 0, H = 0;
    let stars: Star[] = [];
    let comets: Comet[] = [];
    let mouseX = 0.5, mouseY = 0.5;
    let raf = 0;

    const resize = () => {
      W = canvas.width = window.innerWidth;
      H = canvas.height = window.innerHeight;
      stars = Array.from({ length: Math.min(220, Math.floor((W * H) / 6500)) }, () => ({
        x: Math.random() * W,
        y: Math.random() * H,
        r: Math.random() * 1.6 + 0.4,
        depth: Math.random() * 0.8 + 0.2,
        tw: Math.random() * Math.PI * 2,
        tws: Math.random() * 1.5 + 0.4,
        tint: pickTint(),
      }));
    };

    const onMouse = (e: MouseEvent) => {
      mouseX = e.clientX / W;
      mouseY = e.clientY / H;
    };

    let last = 0, cometTimer = 0;
    const frame = (t: number) => {
      const dt = Math.min(0.05, (t - last) / 1000) || 0.016;
      last = t;
      ctx.clearRect(0, 0, W, H);
      const px = (mouseX - 0.5) * 24;
      const py = (mouseY - 0.5) * 24;

      for (const s of stars) {
        s.tw += s.tws * dt;
        const a = 0.35 + 0.65 * (0.5 + 0.5 * Math.sin(s.tw));
        ctx.beginPath();
        ctx.arc(s.x + px * s.depth, s.y + py * s.depth, s.r, 0, 7);
        ctx.fillStyle = `rgba(${s.tint},${a * 0.9})`;
        ctx.fill();
      }

      cometTimer += dt;
      if (cometTimer > 7 && Math.random() < 0.02) {
        comets.push({
          x: Math.random() < 0.5 ? -60 : Math.random() * W,
          y: -60,
          vx: 4 + Math.random() * 4,
          vy: 2 + Math.random() * 2,
          life: 0,
          max: 90 + Math.random() * 60,
        });
        cometTimer = 0;
      }
      comets = comets.filter((c) => c.life < c.max);
      for (const c of comets) {
        c.x += c.vx; c.y += c.vy; c.life++;
        const fade = 1 - c.life / c.max;
        const grad = ctx.createLinearGradient(c.x, c.y, c.x - c.vx * 10, c.y - c.vy * 10);
        grad.addColorStop(0, `rgba(255,255,220,${0.9 * fade})`);
        grad.addColorStop(1, "rgba(79,216,235,0)");
        ctx.strokeStyle = grad;
        ctx.lineWidth = 2.2;
        ctx.beginPath();
        ctx.moveTo(c.x, c.y);
        ctx.lineTo(c.x - c.vx * 10, c.y - c.vy * 10);
        ctx.stroke();
      }
      raf = requestAnimationFrame(frame);
    };

    resize();
    window.addEventListener("resize", resize);
    window.addEventListener("mousemove", onMouse);
    if (reduced) {
      for (const s of stars) {
        ctx.beginPath();
        ctx.arc(s.x, s.y, s.r, 0, 7);
        ctx.fillStyle = `rgba(${s.tint},.75)`;
        ctx.fill();
      }
    } else {
      raf = requestAnimationFrame(frame);
    }
    return () => {
      cancelAnimationFrame(raf);
      window.removeEventListener("resize", resize);
      window.removeEventListener("mousemove", onMouse);
    };
  }, []);

  return <canvas id="starfield" ref={ref} aria-hidden="true" />;
}
