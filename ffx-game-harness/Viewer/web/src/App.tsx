import { AgentPicker } from "./components/AgentPicker";
import { BattleMap } from "./components/BattleMap";
import { CallLog } from "./components/CallLog";
import { FrameRates } from "./components/FrameRates";
import { GameStatus } from "./components/GameStatus";
import { HarnessStatus } from "./components/HarnessStatus";
import { MenuPanel } from "./components/MenuPanel";
import { RoomMap } from "./components/RoomMap";
import { UserToolbar } from "./components/UserToolbar";
import { useViewerState } from "./useViewerState";

export function App() {
  const { viewer, picked, pick } = useViewerState();
  const shown = picked ?? viewer.agent?.holder ?? null;
  const calls = viewer.callsFor === shown ? viewer.calls : null;
  const snapshot = viewer.snapshot && !("error" in viewer.snapshot) ? viewer.snapshot : null;

  return (
    <div className="grid h-screen grid-rows-[auto_1fr] overflow-hidden text-[13px]">
      <header className="flex items-start gap-4 border-b border-base-300 bg-base-200 px-4 py-1.5">
        <div className="min-w-0 flex-1">
          <GameStatus snapshot={viewer.snapshot} failure={viewer.failure} />
          <FrameRates snapshot={viewer.snapshot} harness={viewer.harness} />
          <HarnessStatus harness={viewer.harness} agent={viewer.agent} />
        </div>
        <UserToolbar user={viewer.user} harness={"error" in viewer.harness ? null : viewer.harness} />
      </header>
      <main className="grid min-h-0 grid-cols-1 grid-rows-[55vh_1fr] md:grid-cols-[minmax(0,1.25fr)_minmax(0,1fr)] md:grid-rows-1">
        <section className="relative min-h-0 border-b border-base-300 md:border-r md:border-b-0">
          {viewer.battle ? <BattleMap battle={viewer.battle} menu={snapshot?.menu_choice ?? null} /> : (
            <>
              {snapshot?.menu_choice && <MenuPanel menu={snapshot.menu_choice} />}
              <RoomMap room={viewer.room} mesh={viewer.mesh} meshKey={viewer.meshKey} player={snapshot?.player ?? null}
                       ffxRunning={snapshot != null} />
            </>
          )}
        </section>
        <section className="flex min-h-0 flex-col">
          <AgentPicker agent={viewer.agent} roster={viewer.roster} picked={picked} onPick={pick} keptCalls={calls?.length ?? null} />
          <CallLog shown={shown} calls={calls} daemonPid={"error" in viewer.harness ? null : viewer.harness.daemon_pid} />
        </section>
      </main>
    </div>
  );
}
