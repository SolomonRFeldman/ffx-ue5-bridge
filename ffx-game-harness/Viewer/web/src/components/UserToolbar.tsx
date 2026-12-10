import { type ReactNode, useCallback, useEffect, useRef, useState } from "react";
import { place } from "../agents";
import { captureUrl } from "../captures";
import type { Checkouts, DaemonStatus, HarnessProcess, UserCapture, UserView } from "../state";
import { CaptureDialog } from "./CaptureDialog";

const REASON = "the user, from the viewer";
const WAIT_SECONDS = 24 * 3600;
const IDLE_WARN_SECONDS = 8 * 60;
const SETTINGS = "viewer.userToolbar";
const CAPTURED = ["FFX", "UnrealEditor"];

interface Settings {
  checkout: string | null;
  nativeDisplay: boolean;
  mods: string[];
  standalone: boolean;
}

const defaults: Settings = { checkout: null, nativeDisplay: false, mods: [], standalone: false };

type Call = (method: string, params?: object) => void;

// Bot: The user's own harness controls, a touch-sized page on a narrow screen and compact rows on a wide one: the lease for a checkout (waiting in line like any
// agent), then FFX and UE5, each started and stopped on it with its options, then capture, then the call running. A
// call's outcome is in the call log. One call at a time, which can be cancelled, and a capture beside it. With no daemon
// running (harness null) Take lease starts one.
export function UserToolbar({ user, harness }: { user: UserView | null; harness: DaemonStatus | null }) {
  const [settings, change] = useSettings();
  const [listed, refresh] = useCheckouts();
  if (!user) return null;

  const call: Call = (method, params = {}) => { post("/user/call", { method, params }).catch(console.error); };
  const lease = harness?.lease ?? null;
  const holds = lease?.client === user.client;
  const busy = user.running != null;
  const enabled = holds && !busy;
  const picked = listed?.checkouts.find(c => sameFolder(c.root, settings.checkout))?.root;
  const checkout = picked ?? (holds ? lease!.checkout.root : listed?.checkouts[0]?.root ?? null);
  const switching = holds && checkout != null && !sameFolder(checkout, lease!.checkout.root);

  return (
    <div className="grid grid-cols-[minmax(0,1fr)_auto] items-center gap-x-2 gap-y-3 p-3 lg:w-fit lg:grid-cols-[auto_auto_auto] lg:gap-y-1 lg:px-4 lg:py-2 lg:text-xs">
      <select className="select h-11 w-full text-base lg:select-xs lg:h-6 lg:w-40 lg:text-xs" value={checkout ?? ""} onFocus={refresh} title={checkout ?? undefined}
              onChange={e => change({ checkout: e.target.value })}>
        {listed == null && <option value="">loading checkouts…</option>}
        {listed?.checkouts.map(c => (
          <option key={c.root} value={c.root} title={c.root}>
            {place(c.root)}{c.branch && place(c.root) !== c.branch ? ` (${c.branch})` : ""}
          </option>
        ))}
      </select>
      {holds && !switching
        ? <ToolButton disabled={busy} onClick={() => call("release_harness")}>Release</ToolButton>
        : <ToolButton primary disabled={busy || checkout == null}
                       onClick={() => call("wait_for_harness", { reason: REASON, checkout, timeout_seconds: WAIT_SECONDS })}>
            {switching ? "Switch" : "Take lease"}
          </ToolButton>}
      <LeaseState idle={lease?.idle_seconds ?? null} holds={holds} />

      <App name="FFX" process={owned(harness, "FFX")} enabled={enabled} switching={switching}
           onStart={() => call("start_ffx", { native_display: settings.nativeDisplay })} onStop={() => call("stop_ffx")}>
        <Toggle on={settings.nativeDisplay} onClick={() => change({ nativeDisplay: !settings.nativeDisplay })}>native display</Toggle>
      </App>
      <App name="UE5" process={owned(harness, "UnrealEditor")} enabled={enabled} switching={switching}
           onStart={() => call("start_ue5", { mods: settings.mods.filter(m => listed?.mods.includes(m)), standalone: settings.standalone })}
           onStop={() => call("stop_ue5")}>
        <Toggle on={settings.standalone} onClick={() => change({ standalone: !settings.standalone })}>standalone</Toggle>
        <ModMenu mods={listed?.mods ?? []} picked={settings.mods} onChange={mods => change({ mods })} />
      </App>

      <CaptureRow user={user} anyRunning={harness?.processes.some(p => CAPTURED.includes(p.name)) ?? false} />

      {busy && <Running user={user} inLine={(harness?.queue.findIndex(q => q.client === user.client) ?? -1) + 1} />}
    </div>
  );
}

// Bot: Whether the lease is the user's and how long it has gone without a harness call; the status row names any other
// holder.
function LeaseState({ idle, holds }: { idle: number | null; holds: boolean }) {
  if (!holds) return (
    <span className="col-span-2 text-base-content/60 lg:col-span-1">
      <span className="lg:hidden">Take the lease to start and stop FFX and UE5.</span>
    </span>
  );
  return (
    <span className={`col-span-2 lg:col-span-1 ${idle != null && idle >= IDLE_WARN_SECONDS ? "text-warning" : "text-success"}`}
          title="After 10 idle minutes a waiting agent may take the lease, after 30 it ends; any harness call, or playing the harness's UE5, keeps it active">
      yours{idle != null && idle >= 60 && ` · idle ${Math.floor(idle / 60)}m`}
    </span>
  );
}

// Bot: One app's row: whether the harness runs it, start (restart when running) and stop, and its start options. Start
// runs the lease's checkout, so it waits while another is picked until the lease switches.
function App({ name, process, enabled, switching, onStart, onStop, children }:
             { name: string; process: HarnessProcess | null; enabled: boolean; switching: boolean; onStart: () => void;
               onStop: () => void; children: ReactNode }) {
  return (
    <>
      <span className="flex min-w-0 items-center gap-1.5 lg:w-40" title={process?.build?.checkout}>
        <span className="w-8 font-semibold">{name}</span>
        <span className={`inline-block size-2 shrink-0 rounded-full ${process ? "bg-success" : "border border-base-content/40"}`} />
        <span className="truncate text-base-content/60">{process ? place(process.build?.checkout ?? "?") : "stopped"}</span>
      </span>
      <span className="flex gap-1">
        <ToolButton disabled={!enabled || switching} onClick={onStart}
                     title={switching ? "Switch the lease to the picked checkout first"
                            : process ? "Rebuild, and restart if the checkout's build or these options changed" : undefined}>
          {process ? "Restart" : "Start"}
        </ToolButton>
        <ToolButton disabled={!enabled || !process} onClick={onStop}>Stop</ToolButton>
      </span>
      <span className="col-span-2 flex items-center gap-2 border-b border-base-300 pb-3 lg:col-span-1 lg:gap-1 lg:border-0 lg:pb-0">{children}</span>
    </>
  );
}

// Bot: Screenshots FFX's and UE5's windows, lease or not and beside any other call; the latest is a thumbnail that opens
// it. The dialog keeps the capture it opened on, so a newer one never changes it.
function CaptureRow({ user, anyRunning }: { user: UserView; anyRunning: boolean }) {
  const [shown, setShown] = useState<UserCapture | null>(null);
  const last = user.capture;
  const capture = () => { post("/user/capture", {}).catch(console.error); };

  return (
    <>
      <span className="font-semibold lg:w-40">Capture</span>
      <span className="flex gap-1">
        <ToolButton disabled={user.capturing || !anyRunning} onClick={capture}
                     title={anyRunning ? "Screenshot FFX's and UE5's windows" : "Neither FFX nor UE5 is running"}>
          {user.capturing ? <span className="loading loading-spinner loading-xs" /> : "Capture"}
        </ToolButton>
      </span>
      <span className="col-span-2 flex min-w-0 items-center gap-1 lg:col-span-1">
        {last?.error && <span className="truncate text-error" title={last.error}>failed: {last.error}</span>}
        {last?.result && (
          <button className="flex flex-wrap items-center gap-2 rounded hover:bg-base-300 lg:flex-nowrap lg:gap-1" onClick={() => setShown(last)}
                  title="Open the latest capture">
            {last.result.images.map(image => {
              const url = captureUrl(image.path);
              return url && <img key={image.path} src={url} alt={image.source} className="h-20 w-auto rounded-sm border border-base-300 lg:h-5" />;
            })}
            <span className="text-base-content/60">
              {last.result.images.length === 0 ? "no windows" : new Date(last.time).toLocaleTimeString()}
            </span>
          </button>
        )}
      </span>
      {shown?.result && <CaptureDialog capture={shown.result} time={shown.time} onClose={() => setShown(null)} />}
    </>
  );
}

function Running({ user, inLine }: { user: UserView; inLine: number }) {
  const now = useNow();
  const running = user.running!;
  const seconds = Math.max(0, Math.floor((now - Date.parse(running.since)) / 1000));
  return (
    <span className="col-span-2 flex w-0 min-w-full lg:col-span-3 items-center gap-2">
      <span className="loading loading-spinner loading-xs" />
      <span>{running.method === "wait_for_harness" ? `waiting for the lease${inLine > 0 ? ` · #${inLine} in line` : ""}` : running.method}</span>
      <span className="tabular-nums text-base-content/50">{Math.floor(seconds / 60)}:{String(seconds % 60).padStart(2, "0")}</span>
      <ToolButton onClick={() => post("/user/cancel", {})}>Cancel</ToolButton>
    </span>
  );
}

// Bot: The UE5 mods to enable, a checklist that opens from one button naming them.
function ModMenu({ mods, picked, onChange }: { mods: string[]; picked: string[]; onChange: (mods: string[]) => void }) {
  const [open, setOpen] = useState(false);
  const root = useOutsideClose(open, useCallback(() => setOpen(false), []));
  const kept = picked.filter(mod => mods.includes(mod));
  return (
    <div ref={root} className="relative">
      <button onClick={() => setOpen(!open)} aria-expanded={open} title={kept.join(", ") || "no UE5 mods enabled"}
              className={`flex h-11 w-28 items-center justify-between rounded border px-3 lg:h-5 lg:w-20 lg:px-2 lg:text-[11px]
                          ${kept.length > 0 ? "border-primary bg-primary/15" : "border-base-300 text-base-content/60 hover:border-base-content/30"}`}>
        <span>mods <span className="tabular-nums">{kept.length}</span></span>
        <span className="text-base-content/50">▾</span>
      </button>
      {open && (
        <ul className="fixed inset-x-3 bottom-15 z-30 max-h-[60dvh] overflow-auto lg:absolute lg:inset-x-auto lg:right-0 lg:bottom-auto lg:mt-1 lg:max-h-80 lg:w-56 rounded-box border border-base-300 bg-base-200 p-1 shadow-xl">
          {mods.length === 0 && <li className="px-2 py-1 text-base-content/50">the project has no mods</li>}
          {mods.map(mod => (
            <li key={mod}>
              <label className="flex cursor-pointer items-center gap-3 rounded px-2 py-2.5 lg:gap-2 lg:py-1 hover:bg-base-300">
                <input type="checkbox" className="checkbox checkbox-sm lg:checkbox-xs" checked={kept.includes(mod)}
                       onChange={e => onChange(e.target.checked ? [...kept, mod] : kept.filter(m => m !== mod))} />
                {mod}
              </label>
            </li>
          ))}
          {kept.length > 0 && (
            <li className="border-t border-base-300 pt-1">
              <button className="w-full rounded px-2 py-2.5 text-left lg:py-1 text-base-content/60 hover:bg-base-300" onClick={() => onChange([])}>
                clear
              </button>
            </li>
          )}
        </ul>
      )}
    </div>
  );
}

function ToolButton({ primary, disabled, onClick, title, children }:
                     { primary?: boolean; disabled?: boolean; onClick: () => void; title?: string; children: ReactNode }) {
  return (
    <button disabled={disabled} onClick={onClick} title={title}
            className={`btn h-11 min-h-0 px-4 text-sm font-normal lg:h-5 lg:px-2 lg:text-[11px] ${primary ? "btn-primary" : "btn-ghost border border-base-300"}`}>
      {children}
    </button>
  );
}

function Toggle({ on, onClick, title, children }: { on: boolean; onClick: () => void; title?: string; children: ReactNode }) {
  return (
    <button onClick={onClick} aria-pressed={on} title={title}
            className={`h-11 whitespace-nowrap rounded-full border px-4 lg:h-5 lg:px-2 lg:text-[11px] ${on ? "border-primary bg-primary/15" : "border-base-300 text-base-content/60 hover:border-base-content/30"}`}>
      {children}
    </button>
  );
}

const owned = (harness: DaemonStatus | null, name: string): HarnessProcess | null =>
  harness?.processes.find(p => p.name === name && p.owner === "harness") ?? null;

const sameFolder = (a: string | null, b: string | null) => a != null && b != null && a.toLowerCase() === b.toLowerCase();

async function post(path: string, body: object) {
  const response = await fetch(path, {
    method: "POST",
    headers: { "Content-Type": "application/json", "X-Harness-Viewer": "1" },
    body: JSON.stringify(body),
  });
  if (!response.ok) throw new Error(await response.text());
}

function useOutsideClose(open: boolean, close: () => void) {
  const root = useRef<HTMLDivElement>(null);
  useEffect(() => {
    if (!open) return;
    const onDown = (event: PointerEvent) => { if (!root.current?.contains(event.target as Node)) close(); };
    document.addEventListener("pointerdown", onDown);
    return () => document.removeEventListener("pointerdown", onDown);
  }, [open, close]);
  return root;
}

function useSettings(): [Settings, (change: Partial<Settings>) => void] {
  const [settings, setSettings] = useState<Settings>(() => ({ ...defaults, ...JSON.parse(localStorage.getItem(SETTINGS) ?? "{}") }));
  const change = useCallback((change: Partial<Settings>) => setSettings(previous => {
    const next = { ...previous, ...change };
    localStorage.setItem(SETTINGS, JSON.stringify(next));
    return next;
  }), []);
  return [settings, change];
}

function useCheckouts(): [Checkouts | null, () => void] {
  const [listed, setListed] = useState<Checkouts | null>(null);
  const refresh = useCallback(() => {
    fetch("/checkouts").then(r => r.ok ? r.json() : null).then(found => found && setListed(found)).catch(() => {});
  }, []);
  useEffect(refresh, [refresh]);
  return [listed, refresh];
}

function useNow() {
  const [now, setNow] = useState(Date.now());
  useEffect(() => {
    const timer = window.setInterval(() => setNow(Date.now()), 1000);
    return () => window.clearInterval(timer);
  }, []);
  return now;
}
