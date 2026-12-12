from pathlib import Path
import hashlib
import csv
from collections import defaultdict

DATASET = Path("data/raw/pepper_bell_leaf_disease")
OUTPUT = Path("data/processed/cross_class_duplicates.csv")

hashes = defaultdict(list)

for image_path in DATASET.rglob("*"):
    if not image_path.is_file():
        continue

    if image_path.suffix.lower() not in {".jpg", ".jpeg", ".png"}:
        continue

    try:
        with open(image_path, "rb") as f:
            file_hash = hashlib.sha256(f.read()).hexdigest()

        class_name = image_path.parent.name

        hashes[file_hash].append({
            "class": class_name,
            "path": str(image_path)
        })

    except Exception:
        pass


rows = []

for file_hash, files in hashes.items():

    classes = sorted(set(item["class"] for item in files))

    if len(classes) > 1:

        for item in files:
            rows.append({
                "hash": file_hash,
                "classes": " | ".join(classes),
                "class": item["class"],
                "path": item["path"]
            })


OUTPUT.parent.mkdir(parents=True, exist_ok=True)

with open(OUTPUT, "w", newline="", encoding="utf-8") as f:

    writer = csv.DictWriter(
        f,
        fieldnames=["hash", "classes", "class", "path"]
    )

    writer.writeheader()
    writer.writerows(rows)


groups = len(set(row["hash"] for row in rows))

print()
print("===== AgriSense Cross-Class Report =====")
print(f"Cross-class duplicate groups : {groups}")
print(f"Images involved              : {len(rows)}")
print()
print(f"Report saved to:")
print(OUTPUT)
print()
print("⚠️ No images were deleted or modified.")
