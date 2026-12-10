import { useLayoutEffect, useRef, useState } from "react";
import { captureUrl } from "../captures";
import type { Call, CapturedImage, FrameStrip, RecordedVideo } from "../state";

const STUCK_TO_BOTTOM_PX = 40;

// Bot: The shown agent's harness calls with their raw replies, kept scrolled to the newest while the user is there; a
// newly picked agent opens at its newest. calls are null while the picked agent's are on their way.
export function CallLog({ shown, calls, daemonPid }: { shown: string | null; calls: Call[] | null; daemonPid: number | null }) {
  const log = useRef<HTMLDivElement>(null);
  const atBottom = useRef(true);

  useLayoutEffect(() => {
    atBottom.current = true;
  }, [shown]);

  useLayoutEffect(() => {
    if (atBottom.current && log.current) log.current.scrollTop = log.current.scrollHeight;
  }, [calls]);

  if (!calls) return null;
  const notice = !shown ? "no agent has held the harness" : calls.length ? null : "no harness calls kept for this agent";
  return (
    <div ref={log} className="min-h-0 flex-1 overflow-y-auto overscroll-contain px-2 py-2 lg:px-3.5 lg:py-2.5"
         onScroll={e => {
           const el = e.currentTarget;
           atBottom.current = el.scrollHeight - el.scrollTop - el.clientHeight < STUCK_TO_BOTTOM_PX;
         }}>
      {notice && <p className="mb-2 text-base-content/50">{notice}</p>}
      {calls.map((call, i) => <CallCard key={call.id} call={call} running={i === calls.length - 1 && fromDaemon(call, daemonPid)} />)}
    </div>
  );
}

// Bot: A call id is "<daemon pid>-<n>". A client waits for each reply, so only its newest call, made to the daemon still
// running, can be in progress; any other without a reply was cut off.
function fromDaemon(call: Call, daemonPid: number | null) {
  return daemonPid != null && call.id.startsWith(`${daemonPid}-`);
}

function CallCard({ call, running }: { call: Call; running: boolean }) {
  const tone = !call.done ? (running ? "text-info" : "text-warning") : call.ok ? "" : "text-error";
  return (
    <div className="mb-2.5 rounded-md border border-base-300 bg-base-200">
      <h3 className={`flex flex-wrap gap-x-2.5 border-b border-base-300 px-2.5 py-1.5 font-mono text-[13px] font-semibold ${tone}`}>
        <span className="min-w-0 flex-1 truncate lg:flex-none">{call.method}</span>
        <span className="order-last line-clamp-2 basis-full font-normal break-all text-base-content/50 max-lg:empty:hidden lg:order-none lg:block lg:min-w-0 lg:flex-1 lg:basis-0 lg:truncate">{paramsText(call.params)}</span>
        {call.ms != null && <span className="font-normal text-base-content/50">{seconds(call.ms)}</span>}
        <span className="font-normal text-base-content/50">{new Date(call.time).toLocaleTimeString()}</span>
      </h3>
      <Reply call={call} running={running} />
    </div>
  );
}

const RECORDING_METHODS = new Set(["stop_recording", "wait_for_recording", "trim_recording"]);

function Reply({ call, running }: { call: Call; running: boolean }) {
  if (!call.done) return <Text>{running ? "running…" : "no reply: the connection dropped"}</Text>;
  if (!call.ok) return <Text>{call.error ?? "failed"}</Text>;
  return (
    <>
      {call.method === "capture" && <Captures result={call.result} />}
      {RECORDING_METHODS.has(call.method) && <Recordings result={call.result} />}
      <Text>{readable(call.result)}</Text>
    </>
  );
}

// Bot: The sizes up front reserve each image's and video's space, so loading doesn't push the newest call out of view.
function Captures({ result }: { result: unknown }) {
  const images = (result as { images?: CapturedImage[] } | null)?.images ?? [];
  return images.map(image => {
    const url = captureUrl(image.path);
    if (!url) return null;
    return (
      <div key={image.path} className="px-2.5 py-2">
        <img src={url} title={image.source} width={image.width} height={image.height} className="block h-auto max-w-full" />
      </div>
    );
  });
}

function Recordings({ result }: { result: unknown }) {
  const videos = (result as { videos?: RecordedVideo[] } | null)?.videos ?? [];
  return videos.map(video => {
    const url = captureUrl(video.path);
    if (!url) return null;
    return (
      <div key={video.path} className="px-2.5 py-2">
        <video src={url} title={video.source} width={video.width} height={video.height} controls loop playsInline preload="metadata"
               className="block h-auto max-w-full bg-black" />
        <p className="mt-1 font-mono text-xs text-base-content/50">
          {video.source} · {video.seconds.toFixed(1)}s · {(video.bytes / 1e6).toFixed(1)} MB
          {video.strip && ` · strip: a frame every ${video.strip.every_seconds}s`}
        </p>
        {video.strip && <Strip strip={video.strip} />}
      </div>
    );
  });
}

function Strip({ strip }: { strip: FrameStrip }) {
  const url = captureUrl(strip.path);
  return url ? <img src={url} width={strip.width} height={strip.height} className="mt-1.5 block h-auto max-w-full" /> : null;
}

const FOLDED_LINES = 10;

// Bot: A long reply folds on a narrow screen until tapped open.
function Text({ children }: { children: string }) {
  const [open, setOpen] = useState(false);
  const foldable = children.split("\n", FOLDED_LINES + 1).length > FOLDED_LINES;
  return (
    <>
      <pre className={`overflow-x-auto overflow-y-hidden px-2.5 py-2 font-mono text-xs leading-tight ${foldable && !open ? "max-lg:max-h-40" : ""}`}>
        {children}
      </pre>
      {foldable && (
        <button onClick={() => setOpen(!open)} aria-expanded={open}
                className="h-10 w-full border-t border-base-300 text-xs text-base-content/60 lg:hidden">
          {open ? "show less" : "show all"}
        </button>
      )}
    </>
  );
}

function paramsText(params: unknown) {
  const text = JSON.stringify(params ?? {});
  return text === "{}" ? "" : text;
}

function seconds(ms: number) {
  return ms < 1000 ? `${ms}ms` : `${(ms / 1000).toFixed(1)}s`;
}

// Bot: Replies carry the walkmesh's text map as one string; show its line breaks as the agent reads it. An escaped line
// break is a \n after an even run of backslashes; after an odd run (a path's "\\new-feature") the n is just a letter.
const ESCAPED_LINE_BREAK = /(?<!\\)((?:\\\\)*)(?:\\r)?\\n/g;

function readable(result: unknown) {
  return (JSON.stringify(result, null, 1) ?? "null").replace(ESCAPED_LINE_BREAK, "$1\n");
}
