from pathlib import Path
import hashlib
from collections import defaultdict

DATASET = Path("data/raw/pepper_bell_leaf_disease")

hashes = defaultdict(list)

for image_path in DATASET.rglob("*"):
    if image_path.is_file() and image_path.suffix.lower() in {".jpg", ".jpeg", ".png"}:
        try:
            with open(image_path, "rb") as f:
                file_hash = hashlib.sha256(f.read()).hexdigest()

            hashes[file_hash].append(image_path)

        except Exception:
            pass

duplicate_groups = {
    h: files
    for h, files in hashes.items()
    if len(files) > 1
}

unique_images = len(hashes)
duplicate_groups_count = len(duplicate_groups)
extra_duplicate_files = sum(
    len(files) - 1 for files in duplicate_groups.values()
)

print()
print("===== AgriSense Duplicate Check =====")
print(f"Total files scanned      : {sum(len(x) for x in hashes.values())}")
print(f"Unique images             : {unique_images}")
print(f"Duplicate groups          : {duplicate_groups_count}")
print(f"Extra duplicate files    : {extra_duplicate_files}")

if duplicate_groups_count == 0:
    print("\n✅ No exact duplicate images found!")
else:
    print("\n⚠️ Exact duplicates found.")
    print("No files were deleted.")