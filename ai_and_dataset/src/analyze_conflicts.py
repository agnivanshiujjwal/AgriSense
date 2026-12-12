from pathlib import Path
import hashlib
from collections import defaultdict, Counter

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

        hashes[file_hash].append({
            "class": class_name,
            "path": image_path
        })

    except Exception:
        pass


print()
print("===== AgriSense Conflict Analysis =====")

conflict_number = 0

for file_hash, files in hashes.items():

    classes = [item["class"] for item in files]
    counts = Counter(classes)

    if len(counts) <= 1:
        continue

    conflict_number += 1

    print()
    print(f"CONFLICT #{conflict_number}")
    print("-" * 50)
    print(f"Hash: {file_hash}")

    for class_name, count in counts.items():
        print(f"{class_name}: {count} file(s)")

    print()

    for item in files:
        print(f"  {item['class']}")
        print(f"    {item['path']}")

    # Recommendation only — NO files changed
    if len(counts) == 2:
        most_common = counts.most_common()

        if most_common[0][1] > most_common[1][1]:
            recommended = most_common[0][0]
            print()
            print(f"Recommendation: KEEP {recommended}")
            print("Reason: majority label within this exact-image group")
        else:
            print()
            print("Recommendation: MANUAL REVIEW")
            print("Reason: equal number of labels")

print()
print("===== SUMMARY =====")
print(f"Cross-class conflict groups: {conflict_number}")
print()
print("⚠️ No files were deleted or modified.")