import { type ReactNode, useState } from "react";
import { AgentPicker } from "./components/AgentPicker";
import { BattleMap } from "./components/BattleMap";
import { CallLog } from "./components/CallLog";
import { FrameRates } from "./components/FrameRates";
import { GameStatus } from "./components/GameStatus";
import { HarnessStatus } from "./components/HarnessStatus";
import { MenuPanel } from "./components/MenuPanel";
import { RoomMap } from "./components/RoomMap";
import { StatusHeader } from "./components/StatusHeader";
import { type Tab, TabBar, type TabItem } from "./components/TabBar";
import { UserToolbar } from "./components/UserToolbar";
import { useViewerState } from "./useViewerState";

export function App() {
  const { viewer, picked, pick } = useViewerState();
  const shown = picked ?? viewer.agent?.holder ?? null;
  const calls = viewer.callsFor === shown ? viewer.calls : null;
  const shownActivity = viewer.roster.find(entry => entry.client === shown)?.activity ?? null;
  const snapshot = viewer.snapshot && !("error" in viewer.snapshot) ? viewer.snapshot : null;
  const [pickedTab, setTab] = useState<Tab>("game");
  const tab = pickedTab === "control" && !viewer.user ? "game" : pickedTab;
  const tabs: TabItem[] = [
    { tab: "game", label: viewer.battle ? "Battle" : "Room", busy: false },
    { tab: "calls", label: "Calls", busy: shownActivity != null },
    ...(viewer.user ? [{ tab: "control", label: "Control", busy: viewer.user.running != null } as const] : []),
  ];

  return (
    <div className="grid h-dvh grid-cols-[minmax(0,1fr)] grid-rows-[auto_minmax(0,1fr)_auto] overflow-hidden text-sm
                    lg:grid-cols-[minmax(0,1.25fr)_minmax(0,1fr)] lg:grid-rows-[auto_minmax(0,1fr)] lg:text-[13px]">
      <StatusHeader wide={viewer.user == null}>
        <GameStatus snapshot={viewer.snapshot} failure={viewer.failure} />
        <FrameRates snapshot={viewer.snapshot} harness={viewer.harness} />
        <HarnessStatus harness={viewer.harness} agent={viewer.agent} />
      </StatusHeader>
      <Pane shown={tab === "game"} place="relative lg:border-r lg:border-base-300">
        {viewer.battle ? <BattleMap battle={viewer.battle} menu={snapshot?.menu_choice ?? null} /> : (
          <>
            {snapshot?.menu_choice && <MenuPanel menu={snapshot.menu_choice} />}
            <RoomMap room={viewer.room} mesh={viewer.mesh} meshKey={viewer.meshKey} player={snapshot?.player ?? null}
                     ffxRunning={snapshot != null} />
          </>
        )}
      </Pane>
      <Pane shown={tab === "calls"} place="flex flex-col lg:col-start-2">
        <AgentPicker agent={viewer.agent} roster={viewer.roster} picked={picked} onPick={pick} keptCalls={calls?.length ?? null} />
        <CallLog shown={shown} calls={calls} daemonPid={"error" in viewer.harness ? null : viewer.harness.daemon_pid} />
      </Pane>
      {viewer.user && (
        <Pane shown={tab === "control"} place="overflow-y-auto lg:col-start-2 lg:row-start-1 lg:overflow-visible lg:border-b lg:border-base-300 lg:bg-base-200">
          <UserToolbar user={viewer.user} harness={"error" in viewer.harness ? null : viewer.harness} />
        </Pane>
      )}
      <TabBar items={tabs} shown={tab} onShow={setTab} />
    </div>
  );
}

// Bot: One view. On a narrow screen they share a cell and only the picked one shows; the others stay laid out, so a map
// keeps its size and the log its scroll position. A wide screen shows them all.
function Pane({ shown, place, children }: { shown: boolean; place: string; children: ReactNode }) {
  return (
    <section className={`col-start-1 row-start-2 min-h-0 min-w-0 ${shown ? "" : "max-lg:invisible"} ${place}`}>{children}</section>
  );
}
