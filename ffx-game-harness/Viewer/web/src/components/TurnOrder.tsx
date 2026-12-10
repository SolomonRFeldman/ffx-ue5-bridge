import type { Battle, Fighter } from "../state";

const TURNS_SHOWN = 12;

// Bot: FFX's predicted turns, next on top: a column, or a strip along the top of a narrow pane.
export function TurnOrder({ battle, strip }: { battle: Battle; strip: boolean }) {
  const byChr = new Map(battle.fighters.map(f => [f.chr, f]));
  return (
    <div className={strip ? "flex shrink-0 items-center overflow-x-auto border-b border-base-300 bg-base-200 px-2 py-1"
                          : "flex w-32 flex-none flex-col overflow-hidden border-l border-base-300 bg-base-200 p-2"}>
      <div className={`text-[10px] font-semibold tracking-widest text-base-content/50 uppercase ${strip ? "mr-2" : "mb-1.5 px-1"}`}>Turn</div>
      <ol className={strip ? "flex gap-1" : "flex flex-col gap-1"}>
        {battle.turn_order.slice(0, TURNS_SHOWN).map((chr, i) => <Turn key={i} chr={chr} fighter={byChr.get(chr)} current={i === 0} />)}
      </ol>
    </div>
  );
}

function Turn({ chr, fighter, current }: { chr: number; fighter: Fighter | undefined; current: boolean }) {
  const side = fighter?.enemy ? "border-error/70 bg-error/10" : "border-info/70 bg-info/10";
  const look = current ? "border-warning bg-warning/25 font-semibold text-warning" : side;
  return (
    <li className={`shrink-0 truncate rounded-sm border-l-3 px-2 py-0.5 text-xs ${look}`}>{fighter?.name ?? `chr ${chr}`}</li>
  );
}
