import type { ReactNode } from "react";

interface FieldProps {
  label?: string;
  children: ReactNode;
  hover?: string;
  detail?: boolean;
  prose?: boolean;
}

// Bot: A muted label and its value, as the header rows show facts. A detail hides on a narrow screen until the header
// expands; prose may wrap.
export function Field({ label, children, hover, detail, prose }: FieldProps) {
  return (
    <span title={hover} className={`${prose ? "wrap-anywhere" : "whitespace-nowrap"} ${detail ? "hidden group-data-expanded/status:inline lg:inline" : ""}`}>
      {label && <span className="mr-1 text-base-content/50">{label}</span>}
      {children}
    </span>
  );
}

// Bot: A number at a fixed width, so its changing digits can't push the row into wrapping.
export function Fixed({ width, children }: { width: string; children: number | string }) {
  return <span className="inline-block text-right tabular-nums" style={{ minWidth: width }}>{children}</span>;
}

export function StatusRow({ children }: { children: ReactNode }) {
  return <div className="flex flex-wrap items-baseline gap-x-4 gap-y-1 py-0.5">{children}</div>;
}
