export type Tab = "game" | "calls" | "control";

export interface TabItem {
  tab: Tab;
  label: string;
  busy: boolean;
}

// Bot: Picks the view a screen too narrow for all of them shows; a busy view's tab spins.
export function TabBar({ items, shown, onShow }: { items: TabItem[]; shown: Tab; onShow: (tab: Tab) => void }) {
  return (
    <nav className="row-start-3 flex border-t border-base-300 bg-base-200 lg:hidden">
      {items.map(({ tab, label, busy }) => (
        <button key={tab} onClick={() => onShow(tab)} aria-current={tab === shown ? "page" : undefined}
                className={`flex h-12 flex-1 items-center justify-center gap-2 border-t-2 text-sm font-medium
                            ${tab === shown ? "border-primary text-base-content" : "border-transparent text-base-content/60"}`}>
          {label}
          {busy && <span className="loading loading-spinner loading-xs" />}
        </button>
      ))}
    </nav>
  );
}
