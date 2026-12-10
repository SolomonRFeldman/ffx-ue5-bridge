import type { Fighter, Point } from "./state";

export interface Size {
  width: number;
  height: number;
}

export interface Rect extends Size {
  left: number;
  top: number;
}

// Bot: displaced when the card had to slide off its marker's side, so a line ties the two together.
export interface PlacedCard {
  rect: Rect;
  displaced: boolean;
}

// Bot: The arena seen from above in pixels, turned so the party stands below the enemies.
export interface ArenaFrame {
  toPane: (point: Point) => Point;
  direction: (facing: number) => Point;
}

// Bot: Space the arena leaves clear for the menu.
export interface Inset {
  left: number;
  bottom: number;
}

export type Homes = Record<number, Point>;

export const MARKER_RADIUS = 9;
const CARD_GAP = 8;
const PANE_EDGE = 6;
const MIN_SPAN = 40;
const SLIDES = [0, 30, -30, 60, -60, 90, -90, 130, -130, 180, -180];

// Bot: A fighter is down by its death status: FFX takes the HP off when an attack is confirmed, before the hit shows.
export const isDown = (fighter: Fighter) => fighter.status.includes("death");

export const shownStatuses = (fighter: Fighter) => fighter.status.filter(status => status !== "death");

const cardSize = (fighter: Fighter, compact: boolean) => sizeOf(fighter.enemy, compact, shownStatuses(fighter).length > 0);

function sizeOf(enemy: boolean, compact: boolean, withStatuses: boolean): Size {
  const statusRow = withStatuses && !compact ? 18 : 0;
  if (enemy) return { width: 112, height: 40 + statusRow };
  return compact ? { width: 88, height: 40 } : { width: 136, height: 56 + statusRow };
}

export function frameArena(fighters: Fighter[], homes: Homes, pane: Size, inset: Inset, compact: boolean): ArenaFrame | null {
  const placed = fighters.filter(f => homes[f.chr]);
  if (!placed.length || !pane.width || !pane.height) return null;

  const spots = placed.map(f => ({ enemy: f.enemy, at: flip(homes[f.chr]) }));
  const turn = partyDownRotation(spots.filter(s => !s.enemy).map(s => s.at), spots.filter(s => s.enemy).map(s => s.at));
  const turned = spots.map(s => rotate(s.at, turn));
  const xs = turned.map(p => p[0]), ys = turned.map(p => p[1]);
  const minX = Math.min(...xs), maxX = Math.max(...xs), minY = Math.min(...ys), maxY = Math.max(...ys);

  // Bot: Room for the tallest cards whether or not they show statuses, so a status never moves the map.
  const party = sizeOf(false, compact, true), enemy = sizeOf(true, compact, true);
  const side = Math.max(party.width, enemy.width) / 2 + PANE_EDGE, reach = CARD_GAP + MARKER_RADIUS + PANE_EDGE;
  const left = inset.left + side, top = enemy.height + reach;
  const width = Math.max(1, pane.width - side - left), height = Math.max(1, pane.height - inset.bottom - party.height - reach - top);
  const scale = Math.min(width / Math.max(maxX - minX, MIN_SPAN), height / Math.max(maxY - minY, MIN_SPAN));
  const originX = left + width / 2 - scale * (minX + maxX) / 2;
  const originY = top + height / 2 - scale * (minY + maxY) / 2;

  return {
    toPane: point => {
      const [x, y] = rotate(flip(point), turn);
      return [originX + x * scale, originY + y * scale];
    },
    direction: facing => rotate([Math.cos(facing), -Math.sin(facing)], turn),
  };
}

// Bot: Cards sit on the outer side of their markers (party below, enemies above), clear of the target lines. One that
// would cover a marker, another card or a blocked area flips sides, then slides, and at worst takes the least cover.
export function placeCards(fighters: Fighter[], spots: Record<number, Point>, pane: Size, blocked: Rect[], compact: boolean) {
  const cards: Record<number, PlacedCard> = {};
  const taken = [...blocked];
  const markers = Object.entries(spots).map(([chr, spot]) => ({ chr: Number(chr), rect: around(spot, MARKER_RADIUS + 3) }));

  for (const fighter of fighters.filter(f => spots[f.chr]).sort((a, b) => spots[a.chr][0] - spots[b.chr][0])) {
    const size = cardSize(fighter, compact), [x, y] = spots[fighter.chr];
    const others = [...taken, ...markers.filter(m => m.chr !== fighter.chr).map(m => m.rect)];
    const candidates = SLIDES.flatMap(slide => (fighter.enemy ? [false, true] : [true, false]).map(below => ({
      ...size,
      left: clamp(x - size.width / 2 + slide, PANE_EDGE, pane.width - size.width - PANE_EDGE),
      top: below ? y + MARKER_RADIUS + CARD_GAP : y - MARKER_RADIUS - CARD_GAP - size.height,
    })));
    const covers = candidates.map(rect => cover(rect, others, pane));
    const rect = candidates[covers.indexOf(Math.min(...covers))];
    cards[fighter.chr] = { rect, displaced: Math.abs(rect.left + size.width / 2 - x) > size.width / 2 };
    taken.push(rect);
  }
  return cards;
}

function cover(rect: Rect, others: Rect[], pane: Size) {
  const outside = Math.max(0, PANE_EDGE - rect.top) + Math.max(0, rect.top + rect.height + PANE_EDGE - pane.height);
  return others.reduce((sum, other) => sum + overlap(rect, other), 0) + outside * rect.width;
}

function partyDownRotation(party: Point[], enemies: Point[]) {
  if (!party.length || !enemies.length) return 0;
  const [px, py] = centre(party), [ex, ey] = centre(enemies);
  return Math.hypot(ex - px, ey - py) < 1 ? 0 : -Math.PI / 2 - Math.atan2(ey - py, ex - px);
}

// Bot: FFX's z flipped, as the room map draws it.
const flip = ([x, z]: Point): Point => [x, -z];

function rotate([x, y]: Point, angle: number): Point {
  const cos = Math.cos(angle), sin = Math.sin(angle);
  return [x * cos - y * sin, x * sin + y * cos];
}

function centre(points: Point[]): Point {
  return [points.reduce((sum, p) => sum + p[0], 0) / points.length, points.reduce((sum, p) => sum + p[1], 0) / points.length];
}

const around = ([x, y]: Point, reach: number): Rect => ({ left: x - reach, top: y - reach, width: 2 * reach, height: 2 * reach });

const clamp = (value: number, low: number, high: number) => Math.max(low, Math.min(high, value));

function overlap(a: Rect, b: Rect) {
  const width = Math.min(a.left + a.width, b.left + b.width) - Math.max(a.left, b.left);
  const height = Math.min(a.top + a.height, b.top + b.height) - Math.max(a.top, b.top);
  return width > 0 && height > 0 ? width * height : 0;
}
