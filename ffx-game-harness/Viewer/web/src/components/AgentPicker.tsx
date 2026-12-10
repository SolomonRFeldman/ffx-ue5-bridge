import { useEffect, useRef } from "react";
import { ago, agentLabels, parseClient } from "../agents";
import type { AgentView, RosterEntry } from "../state";

const RECENT_MS = 2 * 3600 * 1000;

interface Props {
  agent: AgentView | null;
  roster: RosterEntry[];
  picked: string | null;
  onPick: (client: string | null) => void;
  keptCalls: number | null;
}

// Bot: Which agent's calls the log shows: the lease holder, following the lease as it moves, or one the user pinned.
// Agents seen in the last two hours are tabs, oldest first; older ones wait in a menu.
export function AgentPicker({ agent, roster, picked, onPick, keptCalls }: Props) {
  const now = Date.now();
  const holder = agent?.holder ?? null;
  const shown = picked ?? holder;
  const unseen = useUnseenCalls(roster, shown);
  const isRecent = (entry: RosterEntry) => entry.client === holder || entry.client === shown || entry.activity != null
                                           || now - Date.parse(entry.last_time) < RECENT_MS;
  const recent = roster.filter(isRecent).sort((a, b) => a.first_time.localeCompare(b.first_time));
  const earlier = roster.filter(entry => !isRecent(entry));
  const labels = agentLabels(recent);
  const shownEntry = roster.find(entry => entry.client === shown) ?? null;

  return (
    <div className="border-b border-base-300 bg-base-200 px-3 pt-2 pb-1.5">
      <div className="flex flex-wrap items-start justify-between gap-2 lg:flex-nowrap lg:justify-start">
        <FollowButton following={picked == null} onClick={() => onPick(null)} />
        <div className="mt-0.5 hidden h-5 w-px shrink-0 bg-base-300 lg:block" />
        {earlier.length > 0 && <EarlierMenu entries={earlier} labels={agentLabels(earlier)} now={now} onPick={onPick} />}
        <div className="flex min-w-0 basis-full gap-1.5 overflow-x-auto lg:flex-1 lg:flex-wrap lg:overflow-visible">
          {recent.length === 0 && <span className="py-1 text-xs text-base-content/50">no agent has used the harness lately</span>}
          {recent.map(entry => (
            <AgentTab key={entry.client} entry={entry} label={labels.get(entry.client)!} now={now}
                      selected={entry.client === shown} holder={entry.client === holder && !!agent?.holds_lease}
                      unseen={entry.client === shown ? 0 : unseen(entry)} onClick={() => onPick(entry.client)} />
          ))}
        </div>
      </div>
      <ShownAgent entry={shownEntry} label={shown ? labels.get(shown) ?? shown : null} following={picked == null}
                  holderLabel={holder && holder !== shown && agent?.holds_lease ? labels.get(holder) ?? holder : null}
                  keptCalls={keptCalls} onFollow={() => onPick(null)} />
    </div>
  );
}

function FollowButton({ following, onClick }: { following: boolean; onClick: () => void }) {
  return (
    <button onClick={onClick} aria-pressed={following}
            title="Show whichever agent holds the harness, switching when the lease moves"
            className={`btn btn-sm shrink-0 gap-1 lg:btn-xs ${following ? "btn-primary" : "btn-ghost border border-base-300"}`}>
      <svg viewBox="0 0 16 16" className="size-3.5" fill="none" stroke="currentColor" strokeWidth="1.6">
        <circle cx="8" cy="8" r="5.5" /><circle cx="8" cy="8" r="1.8" fill="currentColor" />
      </svg>
      Follow lease
    </button>
  );
}

interface TabProps {
  entry: RosterEntry;
  label: string;
  now: number;
  selected: boolean;
  holder: boolean;
  unseen: number;
  onClick: () => void;
}

function AgentTab({ entry, label, now, selected, holder, unseen, onClick }: TabProps) {
  const ended = entry.session == null && parseClient(entry.client) != null;
  return (
    <button onClick={onClick} title={describe(entry, holder)} aria-pressed={selected}
            className={`flex shrink-0 items-center gap-1.5 rounded-md border px-3 py-2 text-sm transition-colors lg:px-2 lg:py-1 lg:text-xs
                        ${selected ? "border-primary bg-primary/15" : "border-base-300 hover:border-base-content/30 hover:bg-base-300/60"}
                        ${ended && !selected ? "text-base-content/50" : ""}`}>
      <StatusDot entry={entry} holder={holder} />
      <span className="max-w-[24ch] truncate lg:max-w-[30ch] font-medium">{label}</span>
      {holder && <span className="badge badge-xs badge-success badge-outline">lease</span>}
      <span className={`tabular-nums ${entry.activity === "waiting" ? "text-warning" : "text-base-content/50"}`}>
        {entry.activity === "waiting" ? "waiting" : entry.activity === "running" ? "now" : ago(entry.last_time, now)}
      </span>
      {unseen > 0 && <span className="badge badge-xs badge-primary" title={`${unseen} new since you last looked`}>+{unseen}</span>}
    </button>
  );
}

function StatusDot({ entry, holder }: { entry: RosterEntry; holder: boolean }) {
  const color = entry.activity === "waiting" ? "bg-warning" : entry.activity === "running" || holder ? "bg-success"
              : entry.session ? "bg-base-content/40" : "bg-transparent border border-base-content/40";
  return (
    <span className="relative flex size-2 shrink-0">
      {entry.activity && <span className={`absolute inline-flex size-full animate-ping rounded-full opacity-60 ${color}`} />}
      <span className={`relative inline-flex size-2 rounded-full ${color}`} />
    </span>
  );
}

function describe(entry: RosterEntry, holder: boolean) {
  const state = entry.activity === "waiting" ? "waiting for the harness" : entry.activity === "running" ? "running a call"
              : holder ? "holds the harness, idle" : entry.session ? "idle" : "session ended";
  return [state, entry.checkout ?? "", entry.client].filter(Boolean).join("\n");
}

function EarlierMenu({ entries, labels, now, onPick }:
                     { entries: RosterEntry[]; labels: Map<string, string>; now: number; onPick: (client: string) => void }) {
  const menu = useRef<HTMLDetailsElement>(null);
  useEffect(() => {
    const close = (event: PointerEvent) => {
      if (menu.current?.open && !menu.current.contains(event.target as Node)) menu.current.open = false;
    };
    document.addEventListener("pointerdown", close);
    return () => document.removeEventListener("pointerdown", close);
  }, []);

  return (
    <details ref={menu} className="dropdown dropdown-end shrink-0 lg:dropdown-start">
      <summary className="btn btn-sm btn-ghost border lg:btn-xs border-base-300 font-normal">{entries.length} earlier ▾</summary>
      <ul className="dropdown-content menu menu-md z-20 mt-1 max-h-[60dvh] w-80 max-w-[calc(100vw-1.5rem)] flex-nowrap lg:menu-sm lg:max-h-96 overflow-y-auto rounded-box border
                     border-base-300 bg-base-200 p-1 shadow-xl">
        {entries.map(entry => (
          <li key={entry.client}>
            <button title={describe(entry, false)} onClick={() => { menu.current!.open = false; onPick(entry.client); }}
                    className="flex items-center gap-2">
              <StatusDot entry={entry} holder={false} />
              <span className="flex-1 truncate">{labels.get(entry.client)}</span>
              <span className="text-xs tabular-nums text-base-content/50">{entry.calls} calls · {ago(entry.last_time, now)}</span>
            </button>
          </li>
        ))}
      </ul>
    </details>
  );
}

interface ShownProps {
  entry: RosterEntry | null;
  label: string | null;
  following: boolean;
  holderLabel: string | null;
  keptCalls: number | null;
  onFollow: () => void;
}

// Bot: Who the log below belongs to, and, when the user pinned someone else, who holds the lease meanwhile.
function ShownAgent({ entry, label, following, holderLabel, keptCalls, onFollow }: ShownProps) {
  if (!label) return null;
  const client = entry && parseClient(entry.client);
  return (
    <div className="mt-1.5 flex flex-wrap items-baseline gap-x-3 gap-y-0.5 text-xs text-base-content/60">
      <span>
        <span className="text-base-content/50">{following ? "following " : "pinned to "}</span>
        <span className="font-semibold text-base-content">{label}</span>
      </span>
      {client && <span className="hidden lg:inline">pid {client.pid}</span>}
      {entry && client && (entry.session
        ? <span title={entry.session.id}>session {entry.session.name ?? entry.session.id.slice(0, 8)}</span>
        : <span>session ended</span>)}
      {entry && <span>{entry.calls} calls{keptCalls != null && entry.calls > keptCalls ? `, newest ${keptCalls} kept` : ""}</span>}
      {holderLabel && (
        <button onClick={onFollow} className="link link-hover text-success" title="Follow the lease holder">
          {holderLabel} holds the lease →
        </button>
      )}
    </div>
  );
}

// Bot: Calls each agent made since the user last watched it. Agents already listed when the page opened start seen. A
// count below the seen one means the server counted again from scratch (a viewer restart, an agent dropped and back).
function useUnseenCalls(roster: RosterEntry[], shown: string | null) {
  const seen = useRef<Map<string, number> | null>(null);
  if (!seen.current && roster.length) seen.current = new Map(roster.map(entry => [entry.client, entry.calls]));
  for (const entry of roster) {
    if (seen.current && (entry.client === shown || entry.calls < (seen.current.get(entry.client) ?? 0))) {
      seen.current.set(entry.client, entry.calls);
    }
  }
  return (entry: RosterEntry) => seen.current ? Math.max(0, entry.calls - (seen.current.get(entry.client) ?? 0)) : 0;
}
