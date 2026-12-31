"""Fails the build if the .geode is for the wrong version or is missing a font."""
import hashlib
import json
import pathlib
import sys
import zipfile

folder, geode, gd = sys.argv[1:4]
path = next(pathlib.Path(folder).rglob("*.geode"))
with zipfile.ZipFile(path) as package:
    names = package.namelist()
    mod = json.loads(package.read("mod.json"))
    print("\n".join(names))

assert mod["geode"] == geode, mod["geode"]
assert mod["gd"]["win"] == gd, mod["gd"]
assert any(n.endswith(".dll") for n in names), "no Windows binary"
fonts = "Poppins-Bold GodoMaum Fredoka-Bold PressStart2P Bungee Orbitron ShareTechMono".split()
missing = [f for f in fonts if f"resources/hearts.lovekeys/{f}.ttf" not in names]
assert not missing, f"missing fonts: {missing}"
print("PACKAGE OK", path.name, mod["geode"], mod["gd"]["win"], hashlib.sha256(path.read_bytes()).hexdigest())
