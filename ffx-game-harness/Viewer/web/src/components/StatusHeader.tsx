import { type ReactNode, useState } from "react";

// Bot: The status rows. A narrow screen shows the essentials until expanded; see Field's detail.
export function StatusHeader({ wide, children }: { wide: boolean; children: ReactNode }) {
  const [expanded, setExpanded] = useState(false);
  return (
    <header data-expanded={expanded || undefined}
            className={`group/status flex max-h-[50dvh] min-w-0 border-b border-base-300 bg-base-200 lg:max-h-none ${wide ? "lg:col-span-2" : ""}`}>
      <div className="min-w-0 flex-1 overflow-y-auto py-1.5 pl-3 sm:max-lg:flex sm:max-lg:flex-wrap sm:max-lg:gap-x-6 lg:px-4">{children}</div>
      <button onClick={() => setExpanded(!expanded)} aria-expanded={expanded} aria-label="Status details"
              className="w-12 shrink-0 text-xl text-base-content/60 lg:hidden">
        {expanded ? "▴" : "▾"}
      </button>
    </header>
  );
}
