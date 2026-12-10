import { memo, useEffect, useMemo, useState } from "react";
import { useElementSize } from "../useElementSize";
import type { Exit, Player, Point, Room, Walkmesh } from "../state";

const TRAIL_LENGTH = 2000;
const MIN_MARKER_UNIT_PX = 5;
const colors = {
  reach: "#2f5d4a", reachEdge: "#3f7a61", cut: "#2a3340", blocked: "#3a2326",
  player: "#ffd34d", stick: "#7fb4ff", trail: "#ffd34d66", exit: "#ff7a59", exitOff: "#6b7380",
};

// Bot: Exit labels as the walkmesh tool's text map marks them.
const mark = (i: number) => (i < 10 ? String(i) : i < 36 ? String.fromCharCode(65 + i - 10) : "*");

// Bot: The room seen from above, FFX's z flipped so north is up; unit is 1% of the room's larger side.
function frame(mesh: Walkmesh) {
  const xs = mesh.vertices.map(v => v[0]), zs = mesh.vertices.map(v => v[1]);
  const minX = Math.min(...xs), maxX = Math.max(...xs), minZ = Math.min(...zs), maxZ = Math.max(...zs);
  const span = Math.max(maxX - minX, maxZ - minZ), pad = span * 0.04;
  const width = maxX - minX + 2 * pad, height = maxZ - minZ + 2 * pad;
  return { viewBox: `${minX - pad} ${-maxZ - pad} ${width} ${height}`, width, height, unit: span / 100 };
}

function reachableFrom(mesh: Walkmesh, start: number) {
  const reached = new Array<boolean>(mesh.triangles.length).fill(false);
  if (start < 0 || start >= reached.length) return reached;
  reached[start] = true;
  const stack = [start];
  while (stack.length) {
    const t = mesh.triangles[stack.pop()!];
    for (const n of [t[3], t[4], t[5]])
      if (n >= 0 && !reached[n] && mesh.triangles[n][6]) { reached[n] = true; stack.push(n); }
  }
  return reached;
}

export function RoomMap({ room, mesh, meshKey, player, ffxRunning }: {
  room: Room; mesh: Walkmesh | null; meshKey: string; player: Player | null; ffxRunning: boolean;
}) {
  if (!mesh) {
    const status = !ffxRunning ? "" : room.mesh_status === "in battle" ? "in battle" : `no walkmesh: ${room.mesh_status}`;
    return <div className="grid h-full place-items-center text-base-content/50">{status}</div>;
  }
  return <MeshView key={meshKey} mesh={mesh} exits={room.exits} player={player} />;
}

// Bot: Keyed by the walkmesh generation, so a new room starts a new trail.
function MeshView({ mesh, exits, player }: { mesh: Walkmesh; exits: Exit[]; player: Player | null }) {
  const { viewBox, width, height, unit } = useMemo(() => frame(mesh), [mesh]);
  const [paneRef, pane] = useElementSize<HTMLDivElement>();
  const pixelsPerUnit = Math.min(pane.width / width, pane.height / height) * unit;
  const markerUnit = pixelsPerUnit > 0 ? unit * Math.max(1, MIN_MARKER_UNIT_PX / pixelsPerUnit) : unit;
  const triangle = player?.triangle ?? -1;
  const reached = useMemo(() => reachableFrom(mesh, triangle), [mesh, triangle]);
  const trail = useTrail(player, unit);

  return (
    <div ref={paneRef} className="relative h-full">
      <svg viewBox={viewBox} className="block h-full w-full">
        <Triangles mesh={mesh} reached={reached} />
        <polyline points={trail.map(p => p.join(",")).join(" ")} fill="none" stroke={colors.trail}
                  strokeWidth={2} vectorEffect="non-scaling-stroke" />
        {exits.map(exit => <ExitMarker key={exit.index} exit={exit} unit={markerUnit} />)}
        {player && <PlayerMarker player={player} unit={markerUnit} />}
      </svg>
      <ExitLegend exits={exits} />
    </div>
  );
}

const Triangles = memo(function Triangles({ mesh, reached }: { mesh: Walkmesh; reached: boolean[] }) {
  return (
    <g>
      {mesh.triangles.map((t, i) => (
        <polygon key={i}
                 points={[t[0], t[1], t[2]].map(v => `${mesh.vertices[v][0]},${-mesh.vertices[v][1]}`).join(" ")}
                 fill={reached[i] ? colors.reach : t[6] ? colors.cut : colors.blocked}
                 stroke={reached[i] ? colors.reachEdge : "#00000055"}
                 strokeWidth={0.6} vectorEffect="non-scaling-stroke" strokeLinejoin="round" />
      ))}
    </g>
  );
});

function useTrail(player: Player | null, unit: number) {
  const [trail, setTrail] = useState<Point[]>([]);
  const x = player?.x, y = player ? -player.z : undefined;
  useEffect(() => {
    if (x === undefined || y === undefined) return;
    setTrail(previous => {
      const last = previous[previous.length - 1];
      if (last && Math.hypot(last[0] - x, last[1] - y) <= unit * 0.5) return previous;
      return [...previous.slice(-(TRAIL_LENGTH - 1)), [x, y]];
    });
  }, [x, y, unit]);
  return trail;
}

function ExitMarker({ exit, unit }: { exit: Exit; unit: number }) {
  const color = exit.armed ? colors.exit : colors.exitOff;
  const mx = (exit.start[0] + exit.end[0]) / 2, mz = -(exit.start[1] + exit.end[1]) / 2;
  return (
    <g>
      <line x1={exit.start[0]} y1={-exit.start[1]} x2={exit.end[0]} y2={-exit.end[1]} stroke={color} strokeWidth={4}
            strokeLinecap="round" vectorEffect="non-scaling-stroke" strokeDasharray={exit.armed ? undefined : "6 5"} />
      <circle cx={mx} cy={mz} r={2.2 * unit} fill={color} />
      <text x={mx} y={mz} fontSize={2.8 * unit} textAnchor="middle" dominantBaseline="central" fill="#111"
            fontWeight={700} className="font-mono">{mark(exit.index)}</text>
    </g>
  );
}

function PlayerMarker({ player, unit }: { player: Player; unit: number }) {
  const x = player.x, y = -player.z;
  const ray = (yaw: number, length: number) => ({ x1: x, y1: y, x2: x + Math.cos(yaw) * length * unit, y2: y - Math.sin(yaw) * length * unit });
  return (
    <g>
      {player.stick_forward_yaw != null && (
        <line {...ray(player.stick_forward_yaw, 7)} stroke={colors.stick} strokeWidth={2} strokeDasharray="3 3"
              vectorEffect="non-scaling-stroke" />
      )}
      <line {...ray(player.facing, 4.5)} stroke={colors.player} strokeWidth={3} vectorEffect="non-scaling-stroke" />
      <circle cx={x} cy={y} r={1.6 * unit} fill={colors.player} stroke="#111" strokeWidth={1.5} vectorEffect="non-scaling-stroke" />
    </g>
  );
}

function ExitLegend({ exits }: { exits: Exit[] }) {
  return (
    <div className="absolute bottom-3 left-3 max-h-[40%] max-w-[calc(100%-1.5rem)] overflow-y-auto rounded-md border border-base-300 bg-base-200/90 px-2.5 py-1.5 font-mono text-xs">
      {exits.length === 0 ? <span className="text-base-content/50">no exits published</span>
        : exits.map(exit => (
            <div key={exit.index} style={{ color: exit.armed ? colors.exit : colors.exitOff }}>
              {mark(exit.index)} → {exit.leads_to.map(([room, entrance]) => `room ${room}/${entrance}`).join(" or ")}
              {!exit.armed && " (off)"}
            </div>
          ))}
    </div>
  );
}
