import { readFileSync } from "node:fs";

const law = readFileSync(new URL("../../design/game/LAW.md", import.meta.url), "utf8");
const section = law.split(/^## V\. Worm Profiles$/m)[1]?.split(/^## /m)[0];
if (!section) throw new Error("Missing Worm Profiles in LAW.md.");
const abilities: Record<string, [name: string, description: string]> = {};
for (const profile of section.split(/^### V\.\d+ /m).slice(1)) {
  const name = profile.match(/^([A-Z]+)/)?.[1].toLowerCase();
  const ability = profile.match(
    /^V\.\d+\.2 \*\*Special Action: (.+?)\.\*\*\s*([\s\S]*?)(?=\n\s*<a |(?![\s\S]))/m,
  );
  if (!name || !ability) throw new Error("Missing Worm profile ability.");
  abilities[name] = [
    ability[1],
    ability[2].trim()
      .replace(/\[([^\]]+)\](?:\(#[^)]*\))?/g, "$1")
      .replaceAll("*", "")
      .replace(/\s+/g, " "),
  ];
}
if (Object.keys(abilities).length !== 12)
  throw new Error("Expected twelve Worm profile abilities.");
process.stdout.write(JSON.stringify(abilities));
