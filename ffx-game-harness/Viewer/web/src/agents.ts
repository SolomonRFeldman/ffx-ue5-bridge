// Bot: How the viewer names checkouts and agents. The harness names an agent "agent pid <pid> in <session folder>",
// once followed by " #<n>".
import type { RosterEntry } from "./state";

const WORKTREE = /\\\.claude\\worktrees\\([^\\]+)/;
const AGENT_CLIENT = /^agent pid (\d+) in (.+?)(?: #\d+)?$/;
const USER_CLIENT = /^user\b/;
const HANDOVER = /^(.*) handed the harness over, asking: ([\s\S]*)$/;

export const place = (folder: string) => folder.match(WORKTREE)?.[1] ?? "main checkout";

export function parseClient(client: string | null) {
  const match = client?.match(AGENT_CLIENT);
  return match ? { pid: match[1], sessionFolder: match[2] } : null;
}

export function parseHandover(reason: string | null) {
  const match = reason?.match(HANDOVER);
  return match ? { client: match[1], question: match[2] } : null;
}

// Bot: An agent goes by the worktree it tests; agents sharing one also show their pid.
export function agentLabels(roster: RosterEntry[]) {
  const names = roster.map(entry => [entry.client, baseLabel(entry)] as const);
  const counts = new Map<string, number>();
  for (const [, name] of names) counts.set(name, (counts.get(name) ?? 0) + 1);
  return new Map(names.map(([client, name]) => {
    const pid = parseClient(client)?.pid;
    return [client, counts.get(name)! > 1 && pid ? `${name} · ${pid}` : name];
  }));
}

function baseLabel(entry: RosterEntry) {
  const client = parseClient(entry.client);
  if (client) return place(entry.checkout ?? client.sessionFolder);
  return USER_CLIENT.test(entry.client) ? "you" : entry.client;
}

export function ago(time: string, now: number) {
  const seconds = Math.max(0, (now - Date.parse(time)) / 1000);
  if (seconds < 60) return "now";
  if (seconds < 3600) return `${Math.floor(seconds / 60)}m`;
  if (seconds < 86400) return `${Math.floor(seconds / 3600)}h`;
  return `${Math.floor(seconds / 86400)}d`;
}
