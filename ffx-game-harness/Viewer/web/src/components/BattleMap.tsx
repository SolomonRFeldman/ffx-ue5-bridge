import { useEffect, useState } from "react";
import { frameArena, isDown, MARKER_RADIUS, placeCards, type ArenaFrame, type Homes, type Rect, type Size } from "../battleLayout";
import type { Battle, Fighter, Menu, Point } from "../state";
import { useElementSize } from "../useElementSize";
import { FighterCard } from "./FighterCard";
import { MenuPanel } from "./MenuPanel";
import { TurnOrder } from "./TurnOrder";

const NARROW = 640;
const COMPACT = 520;
const SHORT = 360;
const TURN_COLUMN = 128;
const MENU_INSET = 190;
const MENU_HEIGHT = 152;
const FACING_LENGTH = MARKER_RADIUS + 7;

// Bot: The battle from above: everyone where FFX has them, their stats, the turn order and who is being targeted.
export function BattleMap({ battle, menu }: { battle: Battle; menu: Menu | null }) {
  const [outerRef, outer] = useElementSize<HTMLDivElement>();
  const [paneRef, pane] = useElementSize<HTMLDivElement>();
  const homes = useHomes(battle);
  const narrow = outer.width < NARROW;

  return (
    <div ref={outerRef} className={`flex h-full ${narrow ? "flex-col" : ""}`}>
      {narrow && <TurnOrder battle={battle} strip />}
      <div ref={paneRef} className="relative min-h-0 min-w-0 flex-1 overflow-hidden">
        <Arena battle={battle} homes={homes} pane={pane} compact={outer.width - TURN_COLUMN < COMPACT || outer.height < SHORT} menu={menu} narrow={narrow} />
        {menu && <MenuPanel menu={menu} inBattle />}
      </div>
      {!narrow && <TurnOrder battle={battle} strip={false} />}
    </div>
  );
}

function Arena({ battle, homes, pane, compact, menu, narrow }: {
  battle: Battle; homes: Homes; pane: Size; compact: boolean; menu: Menu | null; narrow: boolean;
}) {
  const frame = frameArena(battle.fighters, homes, pane, narrow ? { left: 0, bottom: MENU_HEIGHT } : { left: MENU_INSET, bottom: 0 }, compact);
  if (!frame) return null;

  const spots = Object.fromEntries(battle.fighters.filter(f => homes[f.chr]).map(f => [f.chr, frame.toPane(homes[f.chr])]));
  const cards = placeCards(battle.fighters, spots, pane, menu ? [menuRect(menu, pane)] : [], compact);
  const targeted = new Set(battle.targeting ?? []);

  return (
    <>
      <svg className="absolute inset-0 h-full w-full">
        {battle.fighters.filter(f => cards[f.chr]?.displaced).map(({ chr }) => (
          <line key={chr} x1={spots[chr][0]} y1={spots[chr][1]} className="stroke-base-content/25"
                x2={cards[chr].rect.left + cards[chr].rect.width / 2} y2={cards[chr].rect.top + cards[chr].rect.height / 2} />
        ))}
        <TargetLines battle={battle} frame={frame} targeted={targeted} />
        {battle.fighters.map(fighter => (
          <FighterMarker key={fighter.chr} fighter={fighter} frame={frame} acting={fighter.chr === battle.acting}
                         targeted={targeted.has(fighter.chr)} />
        ))}
      </svg>
      {battle.fighters.filter(f => cards[f.chr]).map(fighter => (
        <FighterCard key={fighter.chr} fighter={fighter} rect={cards[fighter.chr].rect} compact={compact}
                     acting={fighter.chr === battle.acting} targeted={targeted.has(fighter.chr)} />
      ))}
    </>
  );
}

function TargetLines({ battle, frame, targeted }: { battle: Battle; frame: ArenaFrame; targeted: Set<number> }) {
  const from = spotOf(battle.fighters.find(f => f.chr === battle.acting), frame);
  if (!from) return null;
  return battle.fighters.filter(f => targeted.has(f.chr) && f.chr !== battle.acting).map(fighter => {
    const to = spotOf(fighter, frame);
    return to && <line key={fighter.chr} x1={from[0]} y1={from[1]} x2={to[0]} y2={to[1]} className="target-line stroke-accent" strokeWidth={2} />;
  });
}

function FighterMarker({ fighter, frame, acting, targeted }: { fighter: Fighter; frame: ArenaFrame; acting: boolean; targeted: boolean }) {
  const spot = spotOf(fighter, frame);
  if (!spot) return null;

  const facing = frame.direction(fighter.place!.facing);
  return (
    <g style={{ transform: `translate(${spot[0]}px, ${spot[1]}px)` }} className="transition-transform duration-150 ease-linear">
      {isDown(fighter) ? <path d="M-6 -6 L6 6 M-6 6 L6 -6" strokeWidth={2.5} strokeLinecap="round" className="stroke-base-content/40" /> : (
        <>
          <line x2={facing[0] * FACING_LENGTH} y2={facing[1] * FACING_LENGTH} strokeWidth={3} strokeLinecap="round"
                className={fighter.enemy ? "stroke-error" : "stroke-info"} />
          <circle r={MARKER_RADIUS} strokeWidth={1.5} className={`stroke-base-100 ${fighter.enemy ? "fill-error" : "fill-info"}`} />
        </>
      )}
      {acting && <circle r={MARKER_RADIUS + 4} className="fill-none stroke-warning" strokeWidth={2} />}
      {targeted && <circle r={MARKER_RADIUS + 7} className="target-line fill-none stroke-accent" strokeWidth={2} />}
    </g>
  );
}

function spotOf(fighter: Fighter | undefined, frame: ArenaFrame): Point | null {
  return fighter?.place ? frame.toPane([fighter.place.x, fighter.place.z]) : null;
}

// Bot: Where each fighter stands between actions, taken while a command waits on the player, so nobody's attack run
// moves the map or the cards.
function useHomes(battle: Battle): Homes {
  const [settled, setSettled] = useState<Homes>({});
  useEffect(() => {
    if (battle.acting === null) return;
    setSettled(previous => {
      const now = placesOf(battle);
      return Object.entries(now).some(([chr, place]) => moved(previous[Number(chr)], place)) ? { ...previous, ...now } : previous;
    });
  }, [battle]);
  return { ...placesOf(battle), ...settled };
}

const moved = (from: Point | undefined, to: Point) => !from || Math.hypot(from[0] - to[0], from[1] - to[1]) > 1;

function placesOf(battle: Battle): Homes {
  return Object.fromEntries(battle.fighters.flatMap(f => f.place ? [[f.chr, [f.place.x, f.place.z] as Point]] : []));
}

// Bot: The space the battle's menu takes at the bottom left, as MenuPanel sizes it.
function menuRect(menu: Menu, pane: Size): Rect {
  const height = Math.min(pane.height * 0.6, 44 + menu.options.length * 24) + 12;
  return { left: 0, top: pane.height - height, width: MENU_INSET, height };
}
