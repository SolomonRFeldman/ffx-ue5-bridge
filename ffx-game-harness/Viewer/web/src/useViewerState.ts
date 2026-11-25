import { useEffect, useState } from "react";
import type { AgentView, Battle, Call, HarnessState, Room, SnapshotState, Walkmesh } from "./state";

const POLL_MS = 150;

export interface Viewer {
  failure: string | null;
  snapshot: SnapshotState;
  battle: Battle | null;
  harness: HarnessState;
  room: Room;
  mesh: Walkmesh | null;
  meshKey: string;
  agent: AgentView | null;
  calls: Call[];
}

const initial: Viewer = {
  failure: null,
  snapshot: null,
  battle: null,
  harness: { error: "not asked yet" },
  room: { mesh_key: null, mesh_status: null, mesh: null, exits: [] },
  mesh: null,
  meshKey: "",
  agent: null,
  calls: [],
};

class ServerFailure extends Error {}

// Bot: Polls /state, keeping the walkmesh and calls the server only resends when they change.
export function useViewerState(): Viewer {
  const [viewer, setViewer] = useState(initial);

  useEffect(() => {
    let meshKey = "", callsVersion = -1, stopped = false, timer = 0;

    async function poll() {
      try {
        const response = await fetch(`/state?mesh=${encodeURIComponent(meshKey)}&calls=${callsVersion}`);
        if (!response.ok) throw new ServerFailure(await response.text());
        const state = await response.json();
        if (state.room.mesh) meshKey = state.room.mesh_key;
        else if (!state.room.mesh_key) meshKey = "";
        if (state.agent.calls) callsVersion = state.agent.version;
        setViewer(previous => ({
          failure: null,
          snapshot: state.snapshot,
          battle: state.battle,
          harness: state.harness,
          room: state.room,
          mesh: state.room.mesh ?? (state.room.mesh_key ? previous.mesh : null),
          meshKey,
          agent: state.agent,
          calls: state.agent.calls ?? previous.calls,
        }));
      } catch (error) {
        const failure = error instanceof ServerFailure ? `viewer failed: ${error.message}` : "viewer server stopped";
        setViewer(previous => ({ ...previous, failure }));
      }
      if (!stopped) timer = window.setTimeout(poll, POLL_MS);
    }

    poll();
    return () => { stopped = true; window.clearTimeout(timer); };
  }, []);

  return viewer;
}
