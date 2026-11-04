// Bot: How the viewer names checkouts and agents. The harness names an agent "agent pid <pid> in <session folder> #<n>".

const WORKTREE = /\\\.claude\\worktrees\\([^\\]+)/;
const AGENT_CLIENT = /^agent pid (\d+) in (.+) #\d+$/;
const HANDOVER = /^(.*) handed the harness over, asking: ([\s\S]*)$/;

export const place = (folder: string) => folder.match(WORKTREE)?.[1] ?? "game folder";

export function parseClient(client: string | null) {
  const match = client?.match(AGENT_CLIENT);
  return match ? { pid: match[1], sessionFolder: match[2] } : null;
}

export function parseHandover(reason: string | null) {
  const match = reason?.match(HANDOVER);
  return match ? { client: match[1], question: match[2] } : null;
}
