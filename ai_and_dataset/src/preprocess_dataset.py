"""
AgriSense - Dataset Preprocessing

Input:
    data/processed/split_dataset

Output:
    data/processed/preprocessed_dataset

Structure:
    preprocessed_dataset/
        train/
        val/
        test/

Images are resized to 224x224.
"""

from pathlib import Path
from PIL import Image
import shutil


# ============================================================
# CONFIG
# ============================================================

BASE_DIR = Path(__file__).resolve().parent.parent

SOURCE_DIR = BASE_DIR / "data" / "processed" / "split_dataset"
OUTPUT_DIR = BASE_DIR / "data" / "processed" / "preprocessed_dataset"

IMAGE_SIZE = (224, 224)

VALID_EXTENSIONS = {".jpg", ".jpeg", ".png", ".bmp", ".webp"}


# ============================================================
# FUNCTIONS
# ============================================================

def preprocess_image(source_path, destination_path):
    """
    Open image, convert to RGB, resize to 224x224
    and save as JPEG.
    """

    try:
        with Image.open(source_path) as img:

            # Convert grayscale/RGBA/etc. to standard RGB
            img = img.convert("RGB")

            # Resize
            img = img.resize(
                IMAGE_SIZE,
                Image.Resampling.LANCZOS
            )

            # Save
            destination_path.parent.mkdir(
                parents=True,
                exist_ok=True
            )

            img.save(
                destination_path,
                format="JPEG",
                quality=95
            )

            return True

    except Exception as e:
        print(f"ERROR: {source_path}")
        print(f"       {e}")
        return False


# ============================================================
# MAIN
# ============================================================

def main():

    print("=" * 60)
    print("AgriSense Dataset Preprocessing")
    print("=" * 60)

    print(f"\nSource:")
    print(SOURCE_DIR)

    print(f"\nOutput:")
    print(OUTPUT_DIR)

    print(f"\nImage size: {IMAGE_SIZE[0]} x {IMAGE_SIZE[1]}")

    if not SOURCE_DIR.exists():
        print("\n❌ ERROR: Split dataset not found.")
        print("Run split_dataset.py first.")
        return

    # Remove old preprocessing output
    if OUTPUT_DIR.exists():

        print("\nRemoving previous preprocessing output...")

        shutil.rmtree(OUTPUT_DIR)

    OUTPUT_DIR.mkdir(
        parents=True,
        exist_ok=True
    )

    total_images = 0
    processed_images = 0
    failed_images = 0

    split_names = ["train", "val", "test"]

    print("\n" + "=" * 60)
    print("PROCESSING")
    print("=" * 60)

    for split in split_names:

        split_source = SOURCE_DIR / split
        split_output = OUTPUT_DIR / split

        if not split_source.exists():

            print(f"\n⚠️ Missing split: {split}")
            continue

        print(f"\n[{split.upper()}]")

        for class_dir in sorted(split_source.iterdir()):

            if not class_dir.is_dir():
                continue

            output_class_dir = split_output / class_dir.name
            output_class_dir.mkdir(
                parents=True,
                exist_ok=True
            )

            images = [
                p for p in class_dir.iterdir()
                if p.is_file()
                and p.suffix.lower() in VALID_EXTENSIONS
            ]

            class_processed = 0
            class_failed = 0

            for index, image_path in enumerate(
                sorted(images),
                start=1
            ):

                total_images += 1

                # New standardized filename
                output_name = (
                    f"{class_dir.name}_{index:05d}.jpg"
                )

                destination = (
                    output_class_dir / output_name
                )

                success = preprocess_image(
                    image_path,
                    destination
                )

                if success:
                    processed_images += 1
                    class_processed += 1
                else:
                    failed_images += 1
                    class_failed += 1

            print(
                f"  {class_dir.name:<35} "
                f"{class_processed:>5} processed"
                + (
                    f" | {class_failed} failed"
                    if class_failed
                    else ""
                )
            )

    # ========================================================
    # SUMMARY
    # ========================================================

    print("\n" + "=" * 60)
    print("PREPROCESSING COMPLETE")
    print("=" * 60)

    print(f"\nImages found     : {total_images}")
    print(f"Images processed : {processed_images}")
    print(f"Images failed    : {failed_images}")

    print(f"\nOutput:")
    print(OUTPUT_DIR)

    if failed_images == 0:
        print("\n✅ All images processed successfully.")
    else:
        print(
            f"\n⚠️ {failed_images} image(s) failed."
        )

    print("\nRaw dataset was NOT modified.")
    print("Split dataset was NOT modified.")

    print("\n" + "=" * 60)
    print("READY FOR PREPROCESSING VERIFICATION")
    print("=" * 60)


if __name__ == "__main__":
    main()