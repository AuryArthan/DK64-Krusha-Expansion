"""Rebuild the local viewer's progression and current variants from a review manifest."""
import argparse
import json
from pathlib import Path
import tempfile


def rebuild(library, manifest):
    target = library/"review.js"
    if not target.is_file() or not (library/"library.js").is_file():
        raise ValueError("Choose a generated workshop library.")
    groups = {"progression":"Progression","variants":"Current variants"}
    config = json.loads(manifest.read_text(encoding="utf-8"))
    if not isinstance(config,dict) or set(config)-groups.keys():
        raise ValueError("Expected progression and/or variants in the review manifest.")
    entries = []
    for key,label in groups.items():
        rows = config.get(key,[])
        if not isinstance(rows,list):
            raise ValueError(f"{key} must be a list.")
        for row in rows:
            if not isinstance(row,dict) or not isinstance(row.get("name"),str) or not row["name"].strip():
                raise ValueError(f"Each {key} entry needs a name.")
            entry = dict(group=row.get("group",label), name=row["name"])
            if not isinstance(entry["group"],str) or not entry["group"].strip():
                raise ValueError(f"Invalid group for {row['name']}.")
            if row.get("selected") is True:
                entry["selected"] = True
            if "actor" in row:
                if "file" in row or not isinstance(row["actor"],str) or not row["actor"]:
                    raise ValueError(f"Choose one base actor or edit file for {row['name']}.")
                entries.append(dict(entry,actor=row["actor"]))
                continue
            if not isinstance(row.get("file"),str) or not row["file"]:
                raise ValueError(f"Missing edit file for {row['name']}.")
            edit = json.loads((manifest.parent/row["file"]).read_text(encoding="utf-8"))
            if not isinstance(edit, dict) or edit.get("format") != "dk64-model-v1" or not edit.get("binding"):
                raise ValueError(f"{row['file']} is not a workshop model export.")
            entries.append(dict(entry,model=edit))
    # Replace only the generated viewer index of edits after every input loads.
    script = "window.dk64Review = " + json.dumps(entries, separators=(",", ":"), allow_nan=False) + ";\n"
    with tempfile.NamedTemporaryFile(dir=library, mode="w", encoding="utf-8", delete=False) as tmp:
        temporary = Path(tmp.name)
    try:
        temporary.write_text(script, encoding="utf-8")
        temporary.replace(target)
    finally:
        temporary.unlink(missing_ok=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library",type=Path)
    parser.add_argument("manifest",type=Path)
    args = parser.parse_args()
    try:
        rebuild(args.library,args.manifest)
    except (OSError,ValueError) as exc:
        parser.exit(1,f"Could not update review: {exc}\n")
