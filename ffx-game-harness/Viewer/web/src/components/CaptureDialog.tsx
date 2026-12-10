import { useEffect } from "react";
import { createPortal } from "react-dom";
import { captureUrl } from "../captures";
import type { CaptureResult } from "../state";

// Bot: A capture's windows side by side, over the page; each image opens full size in a new tab. Escape or a click
// outside closes it.
export function CaptureDialog({ capture, time, onClose }: { capture: CaptureResult; time: string; onClose: () => void }) {
  useEffect(() => {
    const onKey = (event: KeyboardEvent) => { if (event.key === "Escape") onClose(); };
    document.addEventListener("keydown", onKey);
    return () => document.removeEventListener("keydown", onKey);
  }, [onClose]);

  const missing = [...capture.not_running.map(name => `${name} isn't running`),
                   ...capture.not_displayed.map(name => `${name} runs with no window shown`)];
  return createPortal(
    <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/75 p-2 lg:p-4" onClick={onClose}>
      <div className="max-h-full w-full max-w-[96vw] overflow-auto rounded-box border border-base-300 bg-base-200 p-3 text-[13px]"
           onClick={e => e.stopPropagation()}>
        <div className="mb-2 flex items-center gap-3">
          <span className="font-semibold">Capture</span>
          <span className="text-base-content/60">{new Date(time).toLocaleTimeString()}</span>
          {capture.ffx_tick != null && <span className="tabular-nums text-base-content/60">FFX tick {capture.ffx_tick}</span>}
          <span className="hidden flex-1 truncate font-mono text-xs text-base-content/40 lg:inline" title={capture.directory}>{capture.directory}</span>
          <button className="btn btn-square btn-ghost ml-auto lg:btn-xs" onClick={onClose} aria-label="Close">✕</button>
        </div>
        {missing.length > 0 && <p className="mb-2 text-warning">{missing.join(" · ")}</p>}
        <div className={`grid gap-3 ${capture.images.length > 1 ? "lg:grid-cols-2" : ""}`}>
          {capture.images.map(image => {
            const url = captureUrl(image.path);
            return (
              <figure key={image.path} className="min-w-0">
                {url && (
                  <a href={url} target="_blank" rel="noreferrer">
                    <img src={url} width={image.width} height={image.height} className="block h-auto w-full rounded" />
                  </a>
                )}
                <figcaption className="mt-1 font-mono text-xs text-base-content/60">
                  {image.source} · {image.width}×{image.height}
                  {image.blank && <span className="text-warning"> · blank: the window couldn't be read</span>}
                </figcaption>
              </figure>
            );
          })}
        </div>
      </div>
    </div>,
    document.body,
  );
}
