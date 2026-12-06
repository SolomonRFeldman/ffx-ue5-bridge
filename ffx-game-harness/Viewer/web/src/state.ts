// Bot: The /state payload harness_viewer.py serves. Walkmesh and calls only come when they changed since the poll
// that named their key / version.

export type Point = [x: number, z: number];

export interface Player {
  x: number;
  y: number;
  z: number;
  facing: number;
  stick_forward_yaw: number | null;
  triangle: number;
}

export interface Snapshot {
  tick: number;
  level: string;
  room_id: number;
  in_battle: boolean;
  steer: string;
  encounters: string;
  player: Player | null;
  menu_choice: Menu | null;
  frames: FrameRate | null;
}

// Bot: Frames per second over the last second, with the shortest and longest frame time in it, null while nothing draws.
export interface FrameRate {
  fps: number;
  shortest_frame_ms: number | null;
  longest_frame_ms: number | null;
}

// Bot: menu names the window, "message" for FFX's message windows 0-7; cursor is 0-based into options.
export interface Menu {
  window: number;
  menu: string;
  cursor: number;
  options: string[];
}

// Bot: A battle character by FFX's slot (chr); place is null without an actor.
export interface Fighter {
  chr: number;
  enemy: boolean;
  name: string;
  hp: number;
  max_hp: number;
  mp: number;
  max_mp: number;
  status: string[];
  place: { x: number; z: number; facing: number } | null;
}

// Bot: Fighters by chr. acting is null unless a command or target waits on the player; targeting is null unless a target
// is being picked.
export interface Battle {
  acting: number | null;
  turn_order: number[];
  targeting: number[] | null;
  fighters: Fighter[];
}

export type SnapshotState = Snapshot | { error: string } | null;

// Bot: Vertex indices, neighbour indices across edges v0-v1, v1-v2, v2-v0 (-1 a wall), then whether it's walkable.
export type Triangle = [a: number, b: number, c: number, n0: number, n1: number, n2: number, walkable: boolean];

export interface Walkmesh {
  vertices: Point[];
  triangles: Triangle[];
}

export interface Exit {
  index: number;
  armed: boolean;
  leads_to: [room: number, entrance: number][];
  start: Point;
  end: Point;
}

export interface Room {
  mesh_key: string | null;
  mesh_status: string | null;
  mesh: Walkmesh | null;
  exits: Exit[];
}

export interface Build {
  checkout: string;
  hash: string;
  debugger?: boolean;
}

export interface HarnessProcess {
  name: string;
  pid: number;
  owner: string;
  build: Build | null;
}

export interface Lease {
  client: string;
  reason: string;
  checkout: { root: string };
  since_utc: string;
  idle_since_utc: string | null;
  idle_seconds: number | null;
}

// Bot: A place in line for the lease; waiting is false while its client isn't in a wait_for_harness, though it keeps
// its place a while.
export interface QueuedClient {
  client: string;
  reason: string;
  checkout: string;
  waiting: boolean;
}

export interface DaemonStatus {
  daemon_pid: number;
  user_holds_harness: boolean;
  user_reason: string | null;
  lease: Lease | null;
  queue: QueuedClient[];
  processes: HarnessProcess[];
  ffx_ticking: boolean;
  ue5_frames: FrameRate | { error: string } | null;
}

export type HarnessState = DaemonStatus | { error: string };

// Bot: A daemon call from its journal: the method and params as sent, then, once done, the reply.
export interface Call {
  id: string;
  method: string;
  params: unknown;
  time: string;
  checkout: string | null;
  done: boolean;
  ok?: boolean;
  result?: unknown;
  error?: string | null;
  ms?: number;
}

export interface CapturedImage {
  source: string;
  path: string;
  width: number;
  height: number;
  blank: boolean;
}

// Bot: Frame i of a strip, left to right then top to bottom, is the video at i * every_seconds.
export interface FrameStrip {
  path: string;
  width: number;
  height: number;
  every_seconds: number;
  columns: number;
  frames: number;
}

export interface RecordedVideo {
  source: string;
  path: string;
  width: number;
  height: number;
  seconds: number;
  bytes: number;
  strip: FrameStrip | null;
  master: string | null;
  ticks: string | null;
}

export interface ClaudeSession {
  id: string;
  name: string | null;
}

// Bot: "waiting" while its newest call waits for the lease, "running" while another runs, null while idle.
export type Activity = "running" | "waiting" | null;

// Bot: An agent the journal saw lately. calls counts every call it made, not only those kept; session is null once it
// has exited.
export interface RosterEntry {
  client: string;
  first_time: string;
  last_time: string;
  checkout: string | null;
  calls: number;
  activity: Activity;
  session: ClaudeSession | null;
}

// Bot: holder, checkout and session are the lease holder's (or the last one's); shown is whose calls these are. calls and
// roster only come when they changed since the poll that named their calls_key / roster_version.
export interface AgentView {
  holder: string | null;
  checkout: string | null;
  holds_lease: boolean;
  session: ClaudeSession | null;
  shown: string | null;
  calls_key: string;
  roster_version: number;
  calls?: Call[];
  roster?: RosterEntry[];
}

// Bot: The user's own harness client in the viewer: the call it runs, else null, and the last one's reply.
export interface UserView {
  client: string;
  running: { method: string; params: unknown; since: string } | null;
  capturing: boolean;
  capture: UserCapture | null;
}

// Bot: The user's latest toolbar capture: the daemon's capture reply, or why it never got one.
export interface UserCapture {
  result: CaptureResult | null;
  error: string | null;
  time: string;
}

export interface CaptureResult {
  directory: string;
  ffx_tick: number | null;
  images: CapturedImage[];
  not_running: string[];
  not_displayed: string[];
}

// Bot: What /checkouts lists: the checkouts the user can take the harness for, and the UE5 mods start_ue5 can enable.
export interface Checkout {
  root: string;
  branch: string | null;
}

export interface Checkouts {
  checkouts: Checkout[];
  mods: string[];
}

export interface ViewerState {
  snapshot: SnapshotState;
  battle: Battle | null;
  harness: HarnessState;
  room: Room;
  agent: AgentView;
  user: UserView | null;
}
