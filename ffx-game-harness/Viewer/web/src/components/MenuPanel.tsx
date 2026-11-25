import { useEffect, useRef } from "react";
import type { Menu } from "../state";

const MENU_NAMES: Record<string, string> = {
  save_list: "Save list",
  save_confirm: "Save confirm",
  confirm_box: "Confirm",
  popup_list: "List",
  pause_commands: "Pause menu",
  battle_commands: "Commands",
  battle_list: "Battle list",
  battle_party: "Switch in",
};

// Bot: The menu FFX is waiting on, floating over the map so it never moves the page. It follows the cursor.
// In battle it sits at the bottom left, as FFX's does, where BattleMap leaves it space.
export function MenuPanel({ menu, inBattle = false }: { menu: Menu; inBattle?: boolean }) {
  const cursorRow = useRef<HTMLLIElement>(null);
  useEffect(() => cursorRow.current?.scrollIntoView({ block: "nearest" }), [menu.window, menu.cursor]);

  return (
    <div className={`absolute left-3 z-10 flex flex-col rounded-md border border-base-300 bg-base-200 shadow-lg ${
           inBattle ? "bottom-3 max-h-[60%] w-44" : "top-3 max-h-[calc(100%-1.5rem)] w-[min(34rem,calc(100%-1.5rem))]"}`}>
      <div className="flex items-baseline justify-between gap-4 border-b border-base-300 px-3 py-1.5">
        <span className="font-semibold">{MENU_NAMES[menu.menu] ?? "Message"}</span>
        <span className="text-base-content/50 tabular-nums">{menu.cursor + 1}/{menu.options.length}</span>
      </div>
      <ol className="@container min-h-0 overflow-y-auto py-1">
        {menu.options.map((option, i) => (
          <li key={i} ref={i === menu.cursor ? cursorRow : undefined}
              className={i === menu.cursor ? "bg-primary px-3 py-0.5 text-primary-content" : "px-3 py-0.5"}>
            {menu.menu === "save_list" ? <SaveRow label={option} /> : option || <span className="opacity-50">(blank)</span>}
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
