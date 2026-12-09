"""Generate an offline DK64 model workshop from an original US cartridge image."""
import argparse
import base64
import hashlib
import json
from pathlib import Path
import shutil
import struct
import tempfile
import zlib

try:
    from actor import adventure_krusha, export_actor, resource
except ModuleNotFoundError as exc:
    if exc.name != "PIL":
        raise
    raise SystemExit("Install Pillow in the Python environment running this extractor.") from None

ROOT = Path(__file__).resolve().parents[1]
USA_SHA256 = "b6347d9f1f75d38a88d829b4f80b1acf0d93344170a5fbe9546c484dae416ce3"
PLAYERS = (
    ("Donkey", 3, 4), ("Diddy", 0, 2), ("Lanky", 5, 7),
    ("Tiny", 8, 10), ("Chunky", 11, 14), ("Krusha", 0xDA, None),
)
# Original actions outside Krusha's player-slot table (tag barrel and defeat).
KRUSHA_EXTRA_CLIPS = (0x691, 0x692, 0x693)
WEAPON_SLOTS = (0x58, 0x59, 0x5B, 0x5C, 0x5D, 0x5E, 0x60)


def player_clips(rom, rows, column, bones, extras, motions):
    entries = [(f"Player slot {slot:02X}", row[column]) for slot, row in enumerate(rows) if any(row)]
    mapped = {clip for _,clip in entries}
    entries.extend(("Native clip", clip) for clip in extras if clip not in mapped)
    clips = {}
    max_track = max(b["track"] for b in bones)
    for label, clip in entries:
        key = str(clip)
        motion = motions.get(key)
        if motion is None:
            motion = resource(rom, 11, clip)
        if len(motion) < 20 or struct.unpack_from(">H", motion, 4)[0] & 0x20:
            continue
        if motion[17]-1 <= max_track or not motion[18]:
            continue
        motions[key] = motion
        clips[f"{label} [{clip:03X}]"] = key
    return clips


def encoded(data):
    return base64.b64encode(data).decode("ascii")


def load_rom(path):
    if path.stat().st_size != 32 * 1024 * 1024:
        raise ValueError("Expected the original 32 MiB USA cartridge image.")
    raw = bytearray(path.read_bytes())
    if raw[:4] == bytes.fromhex("37804012"):
        raw[::2], raw[1::2] = raw[1::2], raw[::2]
    elif raw[:4] == bytes.fromhex("40123780"):
        raw[0::4], raw[1::4], raw[2::4], raw[3::4] = raw[3::4], raw[2::4], raw[1::4], raw[0::4]
    if hashlib.sha256(raw).hexdigest() != USA_SHA256:
        raise ValueError("ROM does not match the original USA release. European, Japanese and patched ROMs use other data.")
    return raw


def build(rom, out, patched=None):
    scripts = resource(rom, 13, 0)
    first, end = struct.unpack_from(">2I", scripts, 8)
    rows = list(struct.iter_unpack(">7H", scripts[first:end]))
    models, motions, textures, active = {}, {}, {}, set()
    for column, (player, high, low) in enumerate(PLAYERS):
        if player == "Krusha":
            # Keep the original asset key for existing .blend and .dkmodel.json files.
            actors = [("shared/krusha", "multiplayer_low_poly", high)]
            if patched:
                actors.append(("adventure/krusha", "adventure", None))
        else:
            actors = [(f"adventure/{player.lower()}", "adventure", high),
                      (f"multiplayer_low_poly/{player.lower()}", "multiplayer_low_poly", low)]
        for key, group, index in actors:
            path = (out / key).with_suffix(".obj")
            path.parent.mkdir(exist_ok=True)
            extension = patched if index is None else None
            data = extension.actor if extension else resource(rom, 5, index)
            bones, binding, blends, materials = export_actor(path, data, rom, textures, extension)
            active.update(materials)
            extras = KRUSHA_EXTRA_CLIPS if player == "Krusha" else ()
            clips = player_clips(rom, rows, column, bones, extras, motions)
            model = dict(title=player, group=group, bones=bones, binding=binding, clips=clips, actor=key)
            if blends:
                model["blends"] = blends
            model["weaponClips"] = sorted({str(rows[slot][column]) for slot in WEAPON_SLOTS})
            path.with_suffix(".rig.json").write_text(json.dumps(model), encoding="utf-8")
            models[key] = dict(model, obj=path.read_text(encoding="utf-8"))
    texdir = out / "textures"
    texdir.mkdir()
    images = {}
    for idx, image in textures.items():
        name = f"tex_{idx:04X}"
        image.save(texdir / (name+".png"))
        alpha = image.getchannel("A")
        if alpha.getextrema()[0] == 0:
            alpha.save(texdir / (name+"_alpha.png"))
        if idx in active:
            images[name] = [*image.size, encoded(image.tobytes())]
    bundle = dict(models=models, textures=images, motions={k: encoded(v) for k,v in motions.items()})
    (out/"library.js").write_text("window.dk64Library = "+json.dumps(bundle,separators=(",",":"))+";\n", encoding="utf-8")
    (out/"review.js").write_text("window.dk64Review = [];\n", encoding="utf-8")
    html = (ROOT/"index.html").read_text(encoding="utf-8")
    (out/"index.html").write_text(html.replace("<!-- local library -->", '<script defer src="library.js"></script>\n<script defer src="review.js"></script>'), encoding="utf-8")
    for f in ("viewer.js", "motion.js", "style.css"):
        shutil.copyfile(ROOT/f, out/f)
    return len(models), len(motions), len(images)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--out", type=Path, default=ROOT/"local"/"library")
    parser.add_argument("--patched-rom", type=Path, help="Local big-endian Krusha Expansion ROM with a separate Adventure model")
    args = parser.parse_args()
    out = args.out.resolve()
    try:
        rom = load_rom(args.rom)
        patched = None
        if args.patched_rom:
            patched = adventure_krusha(args.patched_rom.read_bytes(), resource(rom, 5, 0xDA))
        if out.exists():
            raise ValueError(f"{out} already exists. Choose a new output directory to preserve local edits.")
        out.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=out.parent) as temp:
            library = Path(temp)/"library"
            library.mkdir()
            models, clips, maps = build(rom, library, patched)
            library.rename(out)
    except (ValueError, OSError, struct.error, zlib.error) as exc:
        parser.exit(1, f"Extraction failed: {exc}\n")
    print(f"Extracted {models} models, {clips} unique clips and {maps} active textures. Open {out/'index.html'}")


if __name__ == "__main__":
    main()
