import { parseClient, parseHandover, place } from "../agents";
import type { AgentView, HarnessProcess, HarnessState, Lease } from "../state";
import { Field, StatusRow } from "./Field";

// Bot: Who holds the harness and what it runs, from the daemon's status.
export function HarnessStatus({ harness, agent }: { harness: HarnessState; agent: AgentView | null }) {
  if ("error" in harness) return <StatusRow><span className="text-error">{harness.error}</span></StatusRow>;

  const { lease } = harness;
  const handover = harness.user_holds_harness ? parseHandover(harness.user_reason) : null;
  return (
    <StatusRow>
      {lease ? <LeaseFields lease={lease} agent={agent} />
             : <>
                 <Field label="lease">free</Field>
                 {agent?.holder && <><span className="text-base-content/50">last held by</span><AgentFields agent={agent} /></>}
               </>}
      {harness.processes.filter(p => p.name !== "fhstage0").map(p => <ProcessField key={p.pid} process={p} lease={lease} />)}
      {harness.user_holds_harness && (
        <div className="basis-full text-warning wrap-anywhere">
          <span className="mr-2 font-semibold">{handover ? "asks you" : "yours"}</span>
          {handover ? handover.question : harness.user_reason}
        </div>
      )}
    </StatusRow>
  );
}

function LeaseFields({ lease, agent }: { lease: Lease; agent: AgentView | null }) {
  return (
    <>
      {agent?.holder === lease.client ? <AgentFields agent={agent} /> : <Field prose label="agent">{lease.client}</Field>}
      {lease.idle_seconds == null ? <span>busy</span> : <Field label="idle">{Math.floor(lease.idle_seconds / 60)}m</Field>}
      <Field detail prose label="for">{lease.reason}</Field>
    </>
  );
}

// Bot: The agent by the worktree it tests, its pid and its Claude Code session.
function AgentFields({ agent }: { agent: AgentView }) {
  const client = parseClient(agent.holder);
  if (!client) return <Field prose label="agent">{agent.holder}</Field>;
  return (
    <>
      <Field label="worktree">{agent.checkout ? place(agent.checkout) : "?"}</Field>
      <Field detail label="pid">{client.pid}</Field>
      {agent.session && (
        <Field detail prose label="claude session" hover={`${agent.session.id} in ${place(client.sessionFolder)}`}>
          {agent.session.name ?? agent.session.id.slice(0, 8)}
        </Field>
      )}
    </>
  );
}

// Bot: A process the harness started names its checkout only when it isn't the lease's.
function ProcessField({ process, lease }: { process: HarnessProcess; lease: Lease | null }) {
  const name = process.name === "UnrealEditor" ? "UE5" : process.name;
  const build = process.build;
  const from = process.owner !== "harness" ? process.owner
             : !build || build.checkout === lease?.checkout.root ? null : place(build.checkout);
  return (
    <span title={build ? `${place(build.checkout)} @${build.hash.slice(0, 7)}` : process.owner} className="whitespace-nowrap">
      {name}
      {from && <span className="ml-1 text-base-content/50">({from})</span>}
      {build?.debugger && <span className="badge badge-sm badge-info ml-1">debugger</span>}
    </span>
  );
}
