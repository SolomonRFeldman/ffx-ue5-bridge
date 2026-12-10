import type { SnapshotState } from "../state";
import { Field, Fixed, StatusRow } from "./Field";

// Bot: Where FFX is, from the mod's snapshot. Fields only show when they say something.
export function GameStatus({ snapshot, failure }: { snapshot: SnapshotState; failure: string | null }) {
  if (failure) return <StatusRow><span className="font-semibold text-error">{failure}</span></StatusRow>;
  if (!snapshot) return <StatusRow><span className="font-semibold">FFX isn't publishing</span></StatusRow>;
  if ("error" in snapshot) return <StatusRow><span className="font-semibold text-error">{snapshot.error}</span></StatusRow>;

  const { player } = snapshot;
  return (
    <StatusRow>
      <span className="text-[15px] font-semibold">{snapshot.level || "(no level)"}</span>
      <Field label="room">{snapshot.room_id}</Field>
      <Field detail label="tick"><Fixed width="7ch">{snapshot.tick}</Fixed></Field>
      <Field detail label="encounters">{snapshot.encounters}</Field>
      {snapshot.in_battle && <span className="badge badge-sm badge-warning">battle</span>}
      {!["Idle", "NoPlayer"].includes(snapshot.steer) && <Field label="steer">{snapshot.steer}</Field>}
      {player && <Field detail>x <Fixed width="5ch">{player.x.toFixed(0)}</Fixed> z <Fixed width="5ch">{player.z.toFixed(0)}</Fixed></Field>}
    </StatusRow>
  );
}
