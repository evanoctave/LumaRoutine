import { useState } from "react";
import { CATEGORIES, DAY_NAMES, WEEK } from "../data";
import { fmt } from "../time";

const CX = 210, CY = 210, R = 165;

function polar(r: number, angleDeg: number): [number, number] {
  const a = ((angleDeg - 90) * Math.PI) / 180;
  return [CX + r * Math.cos(a), CY + r * Math.sin(a)];
}

function arcPath(r: number, a0: number, a1: number): string {
  const [x0, y0] = polar(r, a0);
  const [x1, y1] = polar(r, a1);
  const large = a1 - a0 > 180 ? 1 : 0;
  return `M ${x0} ${y0} A ${r} ${r} 0 ${large} 1 ${x1} ${y1}`;
}

/** 24-hour circular map of today; the star marker is "now". */
export default function OrbitDial({ day, minute }: { day: number; minute: number }) {
  const [tip, setTip] = useState<string | null>(null);

  const blocks = WEEK[day] ?? [];
  const nowAngle = (minute / 1440) * 360;
  const [sx, sy] = polar(R, nowAngle);
  const timeStr = fmt(Math.floor(minute));

  return (
    <div className="dial-wrap">
      <svg viewBox="0 0 420 420" role="img" aria-label="24-hour orbit map of today's schedule">
        <circle cx={CX} cy={CY} r={R} fill="none" stroke="rgba(130,135,220,.15)" strokeWidth="26" />
        {blocks.map((b, i) => {
          const a0 = (b.start / 1440) * 360 + 0.4;
          const a1 = (b.end / 1440) * 360 - 0.4;
          if (a1 <= a0) return null;
          const meta = CATEGORIES[b.cat];
          return (
            <path
              key={i}
              className="dial-arc"
              d={arcPath(R, a0, a1)}
              stroke={meta.color}
              strokeWidth="26"
              fill="none"
              style={{ color: meta.color }}
              onMouseEnter={() => setTip(`${meta.emoji} ${b.label} · ${fmt(b.start)}–${fmt(b.end)}`)}
              onMouseLeave={() => setTip(null)}
            />
          );
        })}
        {Array.from({ length: 8 }, (_, i) => i * 3).map((h) => {
          const ang = (h / 24) * 360;
          const [x0, y0] = polar(R - 22, ang);
          const [x1, y1] = polar(R - 28, ang);
          const [tx, ty] = polar(R - 44, ang);
          const lab = h === 0 ? "12a" : h < 12 ? `${h}a` : h === 12 ? "12p" : `${h - 12}p`;
          return (
            <g key={h}>
              <line x1={x0} y1={y0} x2={x1} y2={y1} stroke="rgba(155,161,212,.5)" strokeWidth="2" />
              <text
                x={tx} y={ty}
                fill="rgba(155,161,212,.75)"
                fontSize="11" fontWeight="600"
                textAnchor="middle" dominantBaseline="middle"
                fontFamily="Space Grotesk, sans-serif"
              >{lab}</text>
            </g>
          );
        })}
        <text x={CX} y={CY - 14} textAnchor="middle" fill="#eef0ff" fontSize="28" fontWeight="700" fontFamily="Space Grotesk, sans-serif">
          {timeStr}
        </text>
        <text x={CX} y={CY + 14} textAnchor="middle" fill="rgba(155,161,212,.8)" fontSize="12" fontWeight="600" fontFamily="Space Grotesk, sans-serif" letterSpacing="2">
          {DAY_NAMES[day].toUpperCase()}
        </text>
        <g transform={`translate(${sx}, ${sy})`}>
          <circle r="15" fill="rgba(255,217,74,.25)" />
          <text textAnchor="middle" dominantBaseline="central" fontSize="22" style={{ filter: "drop-shadow(0 0 6px #ffd94a)" }}>⭐</text>
        </g>
      </svg>
      <div className={`dial-tip ${tip ? "show" : ""}`}>{tip}</div>
    </div>
  );
}
