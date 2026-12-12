from pathlib import Path
from PIL import Image
from collections import Counter

DATASET = Path("data/raw/pepper_bell_leaf_disease")

sizes = Counter()

for image_path in DATASET.rglob("*"):
    if image_path.is_file() and image_path.suffix.lower() in {".jpg", ".jpeg", ".png"}:
        try:
            with Image.open(image_path) as img:
                sizes[img.size] += 1
        except Exception:
            pass

print("\n===== AgriSense Image Dimensions =====")
print(f"Different resolutions: {len(sizes)}\n")

for size, count in sizes.most_common(20):
    print(f"{size[0]} x {size[1]} : {count} images")