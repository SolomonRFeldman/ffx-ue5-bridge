import { useCallback, useEffect, useRef, useState } from "react";
import type { AgentView, Battle, Call, HarnessState, Room, RosterEntry, SnapshotState, UserView, Walkmesh } from "./state";

const POLL_MS = 150;
const PICKED_AGENT = "viewer.pickedAgent";

export interface Viewer {
  failure: string | null;
  snapshot: SnapshotState;
  battle: Battle | null;
  harness: HarnessState;
  room: Room;
  mesh: Walkmesh | null;
  meshKey: string;
  agent: AgentView | null;
  user: UserView | null;
  roster: RosterEntry[];
  calls: Call[];
  callsFor: string | null;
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
  user: null,
  roster: [],
  calls: [],
  callsFor: null,
};

class ServerFailure extends Error {}

// Bot: Polls /state, keeping the walkmesh, calls and roster the server only resends when they change. picked is the
// agent the user chose to watch, null to follow the lease holder; the tab remembers it across reloads, until the
// server's roster no longer lists it.
export function useViewerState() {
  const [viewer, setViewer] = useState(initial);
  const [picked, setPicked] = useState<string | null>(() => sessionStorage.getItem(PICKED_AGENT));
  const pickedRef = useRef(picked);
  const pollNow = useRef<() => void>(() => {});

  const pick = useCallback((client: string | null) => {
    pickedRef.current = client;
    setPicked(client);
    if (client) sessionStorage.setItem(PICKED_AGENT, client);
    else sessionStorage.removeItem(PICKED_AGENT);
    pollNow.current();
  }, []);

  useEffect(() => {
    let meshKey = "", callsKey = "", rosterVersion = -1, stopped = false, timer = 0, inFlight = false;

    async function poll() {
      window.clearTimeout(timer);
      if (inFlight) return;
      inFlight = true;
      try {
        const query = new URLSearchParams({ mesh: meshKey, calls: callsKey, roster: String(rosterVersion),
                                            agent: pickedRef.current ?? "" });
        const response = await fetch(`/state?${query}`);
        if (!response.ok) throw new ServerFailure(await response.text());
        const state = await response.json();
        if (state.room.mesh) meshKey = state.room.mesh_key;
        else if (!state.room.mesh_key) meshKey = "";
        if (state.agent.calls) callsKey = state.agent.calls_key;
        if (state.agent.roster) rosterVersion = state.agent.roster_version;
        const pinnedGone = state.agent.roster && pickedRef.current
                           && !state.agent.roster.some((entry: RosterEntry) => entry.client === pickedRef.current);
        if (pinnedGone) pick(null);
        setViewer(previous => ({
          failure: null,
          snapshot: state.snapshot,
          battle: state.battle,
          harness: state.harness,
          room: state.room,
          mesh: state.room.mesh ?? (state.room.mesh_key ? previous.mesh : null),
          meshKey,
          agent: state.agent,
          user: state.user,
          roster: state.agent.roster ?? previous.roster,
          calls: state.agent.calls ?? previous.calls,
          callsFor: state.agent.calls ? state.agent.shown : previous.callsFor,
        }));
      } catch (error) {
        const failure = error instanceof ServerFailure ? `viewer failed: ${error.message}` : "viewer server stopped";
        setViewer(previous => ({ ...previous, failure }));
      }
      inFlight = false;
      if (!stopped) timer = window.setTimeout(poll, POLL_MS);
    }

    pollNow.current = poll;
    poll();
    return () => { stopped = true; window.clearTimeout(timer); };
  }, [pick]);

  return { viewer, picked, pick };
}
