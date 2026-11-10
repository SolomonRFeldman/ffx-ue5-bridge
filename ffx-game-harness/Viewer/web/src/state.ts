// Bot: The /state payload harness_viewer.py serves. Walkmesh and calls only come when they changed since the poll
// that named their key / version.

export type Point = [x: number, z: number];

export interface Player {
  x: number;
  y: number;
  z: number;
  facing: number;
  stick_yaw: number | null;
  triangle: number;
}

export interface Snapshot {
  tick: number;
  level: string;
  room: number;
  story: number;
  in_battle: boolean;
  event: number;
  steer: string;
  encounters: string;
  player: Player | null;
  menu?: Menu;
}

// Bot: window is a message window 0-7 or one of GameHarnessLayout.cs's MenuWindow values; cursor is 0-based into options.
export interface Menu {
  window: number;
  cursor: number;
  options: string[];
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
  worker: number;
  armed: boolean;
  leads_to: [room: number, entrance: number][];
  start: Point;
  end: Point;
}

export interface Room {
  mesh_key: string | null;
  mesh_status?: string;
  mesh?: Walkmesh;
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

export interface DaemonStatus {
  daemon_pid: number;
  user_holds_harness: boolean;
  user_reason: string | null;
  lease: Lease | null;
  processes: HarnessProcess[];
  ffx_ticking: boolean;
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

export interface AgentView {
  version: number;
  holder: string | null;
  checkout: string | null;
  holds_lease: boolean;
  session: ClaudeSession | null;
  calls?: Call[];
}

export interface ViewerState {
  snapshot: SnapshotState;
  harness: HarnessState;
  room: Room;
  agent: AgentView;
}
