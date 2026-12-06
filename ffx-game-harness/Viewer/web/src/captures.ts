const CAPTURES_DIR = /[\\/]captures[\\/](.+)$/;

// Bot: Where the viewer serves a file the daemon wrote under run/captures; null for one elsewhere.
export function captureUrl(path: string) {
  const relative = path.match(CAPTURES_DIR)?.[1];
  return relative ? "/captures/" + relative.split(/[\\/]/).map(encodeURIComponent).join("/") : null;
}
