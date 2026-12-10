import type { FrameRate, HarnessState, SnapshotState } from "../state";
import { Field, Fixed, StatusRow } from "./Field";

// Bot: FFX's and UE5's frame rates over the last second, with the shortest and longest frame time in it.
export function FrameRates({ snapshot, harness }: { snapshot: SnapshotState; harness: HarnessState }) {
  const ffx = snapshot && !("error" in snapshot) ? snapshot.frames : null;
  const ue5 = "error" in harness ? null : harness.ue5_frames;
  return (
    <StatusRow>
      <Field label="FFX">{ffx ? <Frames frames={ffx} /> : <Absent />}</Field>
      <Field label="UE5">
        {ue5 == null ? <Absent />
          : "error" in ue5 ? <span className="text-error">{ue5.error}</span>
          : <Frames frames={ue5} />}
      </Field>
    </StatusRow>
  );
}

function Frames({ frames }: { frames: FrameRate }) {
  const { shortest_frame_ms: shortest, longest_frame_ms: longest } = frames;
  return (
    <span title="frames per second, and the shortest and longest frame time over the last second">
      <Fixed width="3ch">{frames.fps}</Fixed> fps
      {shortest != null && longest != null && (
        <span className="ml-2 hidden text-base-content/70 group-data-expanded/status:inline lg:inline">
          <Fixed width="4ch">{shortest.toFixed(1)}</Fixed>–<Fixed width="4ch">{longest.toFixed(1)}</Fixed> ms
        </span>
      )}
    </span>
  );
}

function Absent() {
  return <span className="text-base-content/50">—</span>;
}
