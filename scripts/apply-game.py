#!/usr/bin/env python3
from pathlib import Path
import sys

root = Path(sys.argv[1])
overlay = Path(__file__).parent.parent
shelf = root / "src/apps_local/Shelf.cpp"
text = shelf.read_text(encoding="utf-8")
if '#include "nightcity/NightCityRedActivity.h"' not in text:
    text = text.replace('#include "minesweeper/MinesweeperActivity.h"', '#include "minesweeper/MinesweeperActivity.h"\n#include "nightcity/NightCityRedActivity.h"')
if '{"NIGHT CITY RED", &icon_dungeon_32, &NightCityRedActivity::create}' not in text:
    text = text.replace('constexpr shelf::Item kGames[] = {', 'constexpr shelf::Item kGames[] = {\n    {"NIGHT CITY RED", &icon_dungeon_32, &NightCityRedActivity::create},')
shelf.write_text(text, encoding="utf-8")
dest = root / "src/apps_local/nightcity"
dest.mkdir(parents=True, exist_ok=True)
for name in ("NightCityRedActivity.h", "NightCityRedActivity.cpp", "NightCityRules.h", "NightCityCampaignSave.h"):
    (dest / name).write_text((overlay / "game" / name).read_text(encoding="utf-8"), encoding="utf-8")
print("Night City RED overlay applied.")
