from pathlib import Path
import hashlib
from collections import defaultdict

DATASET = Path("data/raw/pepper_bell_leaf_disease")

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
        hashes[file_hash].append(class_name)

    except Exception:
        pass

cross_class = {}

for file_hash, classes in hashes.items():
    unique_classes = set(classes)

    if len(unique_classes) > 1:
        cross_class[file_hash] = unique_classes

print()
print("===== AgriSense Cross-Class Duplicate Check =====")
print(f"Total images              : {sum(len(v) for v in hashes.values())}")
print(f"Unique image hashes       : {len(hashes)}")
print(f"Cross-class duplicate groups : {len(cross_class)}")

if cross_class:
    print("\n⚠️ Cross-class duplicates detected.")
    print("Original dataset has NOT been modified.")
else:
    print("\n✅ No cross-class duplicates found.")