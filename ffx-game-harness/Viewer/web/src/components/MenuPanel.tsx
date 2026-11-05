import { useEffect, useRef } from "react";
import type { Menu } from "../state";

// Bot: Mirrors GameHarnessLayout.cs's MenuWindow.
const MENU_NAMES: Record<number, string> = {
  8: "Save list",
  9: "Save confirm",
  10: "Confirm",
  11: "List",
  12: "Pause menu",
  13: "Battle commands",
  14: "Battle list",
};
const SAVE_LIST = 8;

// Bot: The menu FFX is waiting on, floating over the map so it never moves the page. It follows the cursor.
export function MenuPanel({ menu }: { menu: Menu }) {
  const cursorRow = useRef<HTMLLIElement>(null);
  useEffect(() => cursorRow.current?.scrollIntoView({ block: "nearest" }), [menu.window, menu.cursor]);

  return (
    <div className="absolute top-3 left-3 z-10 flex max-h-[calc(100%-1.5rem)] w-[min(34rem,calc(100%-1.5rem))] flex-col rounded-md border border-base-300 bg-base-200 shadow-lg">
      <div className="flex items-baseline justify-between gap-4 border-b border-base-300 px-3 py-1.5">
        <span className="font-semibold">{MENU_NAMES[menu.window] ?? "Message"}</span>
        <span className="text-base-content/50 tabular-nums">{menu.cursor + 1}/{menu.options.length}</span>
      </div>
      <ol className="@container min-h-0 overflow-y-auto py-1">
        {menu.options.map((option, i) => (
          <li key={i} ref={i === menu.cursor ? cursorRow : undefined}
              className={i === menu.cursor ? "bg-primary px-3 py-0.5 text-primary-content" : "px-3 py-0.5"}>
            {menu.window === SAVE_LIST ? <SaveRow label={option} /> : option || <span className="opacity-50">(blank)</span>}
          </li>
        ))}
      </ol>
    </div>
  );
}

// Bot: The mod sends "slot: location | date | Play Time: time". Columns drop off as the panel narrows, date first.
function SaveRow({ label }: { label: string }) {
  const [slotAndLocation, date, playTime] = label.split(" | ");
  const colon = slotAndLocation.indexOf(": ");
  if (colon < 0 || date === undefined || playTime === undefined) return <>{label}</>;

  return (
    <div className="grid grid-cols-[2.5ch_minmax(0,1fr)_auto] gap-x-3 tabular-nums @md:grid-cols-[2.5ch_minmax(0,1fr)_auto_auto]">
      <span className="text-right opacity-60">{slotAndLocation.slice(0, colon)}</span>
      <span className="truncate" title={slotAndLocation.slice(colon + 2)}>{slotAndLocation.slice(colon + 2)}</span>
      <span className="hidden opacity-60 @md:inline">{date.split(/\s+/)[0]}</span>
      <span className="opacity-60">{playTime.slice(playTime.lastIndexOf(" ") + 1)}</span>
    </div>
  );
}
