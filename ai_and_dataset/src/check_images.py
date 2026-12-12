from pathlib import Path
from PIL import Image

DATASET = Path("data/raw/pepper_bell_leaf_disease")

valid = 0
corrupt = []

extensions = {".jpg", ".jpeg", ".png", ".JPG", ".JPEG", ".PNG"}

for image_path in DATASET.rglob("*"):
    if image_path.is_file() and image_path.suffix in extensions:
        try:
            with Image.open(image_path) as img:
                img.verify()
            valid += 1
        except Exception as e:
            corrupt.append((str(image_path), str(e)))

print("\n===== AgriSense Image Check =====")
print(f"Valid images   : {valid}")
print(f"Corrupt images : {len(corrupt)}")

if corrupt:
    print("\nCorrupt files:")
    for path, error in corrupt:
        print(path)
        print("Error:", error)
else:
    print("\n✅ No corrupted images found!")