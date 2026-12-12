from pathlib import Path
from PIL import Image

BASE_DIR = Path(__file__).resolve().parent.parent
DATASET_DIR = BASE_DIR / "data" / "processed" / "preprocessed_dataset"

EXPECTED_SIZE = (224, 224)
SPLITS = ["train", "val", "test"]

VALID_EXTENSIONS = {".jpg", ".jpeg", ".png"}

total = 0
bad_size = 0
bad_image = 0
bad_mode = 0

print("=" * 65)
print("AgriSense Preprocessed Dataset Verification")
print("=" * 65)

print(f"\nDataset: {DATASET_DIR}")

if not DATASET_DIR.exists():
    print("\n❌ Preprocessed dataset not found.")
    raise SystemExit(1)

classes = sorted([
    p.name for p in (DATASET_DIR / "train").iterdir()
    if p.is_dir()
])

print(f"\nClasses found: {len(classes)}")

for c in classes:
    print(f"  - {c}")

print("\n" + "=" * 65)
print("IMAGE VERIFICATION")
print("=" * 65)

for split in SPLITS:

    print(f"\n[{split.upper()}]")

    split_dir = DATASET_DIR / split

    for class_name in classes:

        class_dir = split_dir / class_name

        files = [
            p for p in class_dir.iterdir()
            if p.is_file()
            and p.suffix.lower() in VALID_EXTENSIONS
        ]

        class_total = 0

        for image_path in files:

            total += 1
            class_total += 1

            try:
                with Image.open(image_path) as img:

                    if img.size != EXPECTED_SIZE:
                        bad_size += 1
                        print(
                            f"❌ BAD SIZE: {image_path.name} "
                            f"{img.size}"
                        )

                    if img.mode != "RGB":
                        bad_mode += 1
                        print(
                            f"❌ BAD MODE: {image_path.name} "
                            f"{img.mode}"
                        )

                    img.verify()

            except Exception as e:

                bad_image += 1

                print(
                    f"❌ BAD IMAGE: {image_path.name}"
                )
                print(f"   {e}")

        print(
            f"  {class_name:<35} {class_total:>5}"
        )


print("\n" + "=" * 65)
print("FINAL VERIFICATION")
print("=" * 65)

print(f"\nTotal images checked : {total}")
print(f"Expected size        : 224 x 224")
print(f"Bad dimensions       : {bad_size}")
print(f"Bad RGB mode         : {bad_mode}")
print(f"Corrupt images       : {bad_image}")

if (
    total == 8218
    and bad_size == 0
    and bad_mode == 0
    and bad_image == 0
):
    print("\n🎉 PREPROCESSING VERIFICATION PASSED!")
    print("\n✅ 8218 images verified")
    print("✅ All images are 224 x 224")
    print("✅ All images are RGB")
    print("✅ No corrupt images detected")
    print("✅ Train/Val/Test structure valid")
    print("\n🚀 DATASET IS READY FOR MODEL TRAINING!")

else:
    print("\n❌ VERIFICATION FAILED")
    print("Check the errors above before training.")

print("\n" + "=" * 65)