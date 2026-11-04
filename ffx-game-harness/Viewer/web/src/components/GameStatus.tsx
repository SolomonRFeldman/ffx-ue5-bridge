import type { SnapshotState } from "../state";
import { Field, StatusRow } from "./Field";

// Bot: Where FFX is, from the mod's snapshot. Fields only show when they say something.
export function GameStatus({ snapshot, failure }: { snapshot: SnapshotState; failure: string | null }) {
  if (failure) return <StatusRow><span className="font-semibold text-error">{failure}</span></StatusRow>;
  if (!snapshot) return <StatusRow><span className="font-semibold">FFX isn't publishing</span></StatusRow>;
  if ("error" in snapshot) return <StatusRow><span className="font-semibold text-error">{snapshot.error}</span></StatusRow>;

  const { player, menu } = snapshot;
  return (
    <StatusRow>
      <span className="text-[15px] font-semibold">{snapshot.level || "(no level)"}</span>
      <Field label="room">{snapshot.room}</Field>
      <Field label="tick">{snapshot.tick}</Field>
      <Field label="encounters">{snapshot.encounters}</Field>
      {snapshot.in_battle && <span className="badge badge-sm badge-warning">battle</span>}
      {!["Idle", "NoPlayer"].includes(snapshot.steer) && <Field label="steer">{snapshot.steer}</Field>}
      {player && <Field>x {player.x.toFixed(0)} z {player.z.toFixed(0)}</Field>}
      {menu && (
        <Field label="menu">
          {menu.options.map((option, i) => (
            <span key={i} className={i === menu.cursor ? "mx-1 rounded bg-primary px-1 text-primary-content" : "mx-1"}>
              {option}
            </span>
          ))}
        </Field>
      )}
    </StatusRow>
  );
}
