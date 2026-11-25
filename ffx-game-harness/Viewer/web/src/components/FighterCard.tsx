import { isDown, shownStatuses, type Rect } from "../battleLayout";
import type { Fighter } from "../state";

// Bot: A fighter's name, HP, the party's MP and statuses, beside its marker. Its heights are battleLayout.ts's cardSize.
export function FighterCard({ fighter, rect, compact, acting, targeted }: {
  fighter: Fighter; rect: Rect; compact: boolean; acting: boolean; targeted: boolean;
}) {
  const down = isDown(fighter);
  const outline = targeted ? "border-accent ring-1 ring-accent" : acting ? "border-warning/80" : "border-base-300";
  const statuses = shownStatuses(fighter);
  const hp = down && fighter.enemy ? "dead" : compact ? fighter.hp : `${fighter.hp}/${fighter.max_hp}`;
  return (
    <div style={{ ...rect }} title={fighter.status.join(", ") || undefined}
         className={`absolute overflow-hidden rounded-md border bg-base-200/95 px-2 py-1 text-[11px] leading-4 shadow transition-all duration-300 ${outline} ${down ? "opacity-45" : ""}`}>
      <div className="flex items-baseline justify-between gap-2">
        <span className={`truncate font-semibold ${down ? "line-through" : acting ? "text-warning" : ""}`}>{fighter.name}</span>
        <span className="text-[10px] whitespace-nowrap text-base-content/70 tabular-nums">{hp}</span>
      </div>
      <Bar value={fighter.hp} max={fighter.max_hp} look={`mt-1 h-1.5 ${hpColor(fighter)}`} />
      {!fighter.enemy && !compact && (
        <div className="mt-0.5 flex items-center gap-1.5 text-[10px] text-base-content/60 tabular-nums">
          <span className="flex-1"><Bar value={fighter.mp} max={fighter.max_mp} look="h-1 text-info/80" /></span>
          <span className="whitespace-nowrap">{fighter.mp}/{fighter.max_mp}</span>
        </div>
      )}
      {!compact && statuses.length > 0 && (
        <div className="mt-0.5 flex gap-1 overflow-hidden">
          {statuses.map(status => <span key={status} className="rounded-sm bg-base-300 px-1 text-[10px] leading-4 whitespace-nowrap">{status}</span>)}
        </div>
      )}
    </div>
  );
}

function Bar({ value, max, look }: { value: number; max: number; look: string }) {
  const percent = max > 0 ? Math.max(0, Math.min(100, value / max * 100)) : 0;
  return (
    <div className={`overflow-hidden rounded-full bg-base-300 ${look}`}>
      <div className="h-full rounded-full bg-current transition-[width] duration-500" style={{ width: `${percent}%` }} />
    </div>
  );
}

function hpColor(fighter: Fighter) {
  const share = fighter.max_hp > 0 ? fighter.hp / fighter.max_hp : 0;
  return share > 0.5 ? "text-success" : share > 0.25 ? "text-warning" : "text-error";
}
