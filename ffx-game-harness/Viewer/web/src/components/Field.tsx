import type { ReactNode } from "react";

// Bot: A muted label and its value, as the header rows show facts.
export function Field({ label, children, hover }: { label?: string; children: ReactNode; hover?: string }) {
  return (
    <span title={hover} className="whitespace-nowrap">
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
