import type { SnapshotState } from "../state";
import { Field, StatusRow } from "./Field";

// Bot: Where FFX is, from the mod's snapshot. Fields only show when they say something. Numbers keep a fixed width so
// their changing digits can't push the row into wrapping.
export function GameStatus({ snapshot, failure }: { snapshot: SnapshotState; failure: string | null }) {
  if (failure) return <StatusRow><span className="font-semibold text-error">{failure}</span></StatusRow>;
  if (!snapshot) return <StatusRow><span className="font-semibold">FFX isn't publishing</span></StatusRow>;
  if ("error" in snapshot) return <StatusRow><span className="font-semibold text-error">{snapshot.error}</span></StatusRow>;

  const { player } = snapshot;
  return (
    <StatusRow>
      <span className="text-[15px] font-semibold">{snapshot.level || "(no level)"}</span>
      <Field label="room">{snapshot.room_id}</Field>
      <Field label="tick"><Fixed width="7ch">{snapshot.tick}</Fixed></Field>
      <Field label="encounters">{snapshot.encounters}</Field>
      {snapshot.in_battle && <span className="badge badge-sm badge-warning">battle</span>}
      {!["Idle", "NoPlayer"].includes(snapshot.steer) && <Field label="steer">{snapshot.steer}</Field>}
      {player && <Field>x <Fixed width="5ch">{player.x.toFixed(0)}</Fixed> z <Fixed width="5ch">{player.z.toFixed(0)}</Fixed></Field>}
    </StatusRow>
  );
}

function Fixed({ width, children }: { width: string; children: number | string }) {
  return <span className="inline-block text-right tabular-nums" style={{ minWidth: width }}>{children}</span>;
}
