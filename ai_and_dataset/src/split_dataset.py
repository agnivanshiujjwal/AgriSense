"""
AgriSense - Dataset Splitter
----------------------------
Splits the cleaned Pepper Bell dataset into:

    Train      70%
    Validation 15%
    Test       15%

Input:
    data/processed/clean_dataset/

Output:
    data/processed/split_dataset/
        train/
        val/
        test/

The original clean dataset is NOT modified.
"""

from pathlib import Path
import random
import shutil


# ============================================================
# CONFIGURATION
# ============================================================

SOURCE_DIR = Path("data/processed/clean_dataset")
OUTPUT_DIR = Path("data/processed/split_dataset")

TRAIN_RATIO = 0.70
VAL_RATIO = 0.15
TEST_RATIO = 0.15

RANDOM_SEED = 42

IMAGE_EXTENSIONS = {".jpg", ".jpeg", ".png"}


# ============================================================
# VALIDATE RATIOS
# ============================================================

if abs(TRAIN_RATIO + VAL_RATIO + TEST_RATIO - 1.0) > 1e-6:
    raise ValueError("Train + Validation + Test ratios must equal 1.0")


# ============================================================
# CHECK SOURCE
# ============================================================

if not SOURCE_DIR.exists():
    raise FileNotFoundError(
        f"Clean dataset not found:\n{SOURCE_DIR.resolve()}"
    )


# ============================================================
# GET CLASSES
# ============================================================

classes = sorted(
    folder.name
    for folder in SOURCE_DIR.iterdir()
    if folder.is_dir()
)

if not classes:
    raise RuntimeError("No class folders found in clean_dataset.")


print()
print("=" * 60)
print("AgriSense Dataset Split")
print("=" * 60)

print(f"Source dataset : {SOURCE_DIR.resolve()}")
print(f"Output dataset : {OUTPUT_DIR.resolve()}")
print(f"Classes found  : {len(classes)}")
print()

print("Classes:")
for class_name in classes:
    print(f"  - {class_name}")

print()


# ============================================================
# PREPARE OUTPUT
# ============================================================

if OUTPUT_DIR.exists():
    print("⚠️ Existing split_dataset found.")
    print("Removing old split dataset...")
    shutil.rmtree(OUTPUT_DIR)

for split in ["train", "val", "test"]:
    for class_name in classes:
        (OUTPUT_DIR / split / class_name).mkdir(
            parents=True,
            exist_ok=True
        )


# ============================================================
# RANDOM GENERATOR
# ============================================================

random.seed(RANDOM_SEED)


# ============================================================
# SPLIT EACH CLASS
# ============================================================

total_source = 0
total_train = 0
total_val = 0
total_test = 0

summary = []


for class_name in classes:

    class_dir = SOURCE_DIR / class_name

    images = [
        file
        for file in class_dir.iterdir()
        if file.is_file()
        and file.suffix.lower() in IMAGE_EXTENSIONS
    ]

    images.sort()

    random.shuffle(images)

    total = len(images)

    if total == 0:
        print(f"⚠️ WARNING: {class_name} contains no images.")
        continue

    # --------------------------------------------------------
    # Calculate split sizes
    # --------------------------------------------------------

    train_count = int(total * TRAIN_RATIO)
    val_count = int(total * VAL_RATIO)

    # Remaining images go to test
    test_count = total - train_count - val_count

    # --------------------------------------------------------
    # Create split lists
    # --------------------------------------------------------

    train_images = images[:train_count]

    val_images = images[
        train_count:
        train_count + val_count
    ]

    test_images = images[
        train_count + val_count:
    ]

    # --------------------------------------------------------
    # Copy files
    # --------------------------------------------------------

    for image in train_images:
        shutil.copy2(
            image,
            OUTPUT_DIR / "train" / class_name / image.name
        )

    for image in val_images:
        shutil.copy2(
            image,
            OUTPUT_DIR / "val" / class_name / image.name
        )

    for image in test_images:
        shutil.copy2(
            image,
            OUTPUT_DIR / "test" / class_name / image.name
        )

    # --------------------------------------------------------
    # Update totals
    # --------------------------------------------------------

    total_source += total
    total_train += train_count
    total_val += val_count
    total_test += test_count

    summary.append(
        (
            class_name,
            total,
            train_count,
            val_count,
            test_count
        )
    )


# ============================================================
# PRINT SUMMARY
# ============================================================

print()
print("=" * 60)
print("SPLIT COMPLETE")
print("=" * 60)

print()
print(
    f"{'Class':35}"
    f"{'Total':>8}"
    f"{'Train':>8}"
    f"{'Val':>8}"
    f"{'Test':>8}"
)

print("-" * 67)

for class_name, total, train, val, test in summary:

    print(
        f"{class_name:35}"
        f"{total:>8}"
        f"{train:>8}"
        f"{val:>8}"
        f"{test:>8}"
    )

print("-" * 67)

print(
    f"{'TOTAL':35}"
    f"{total_source:>8}"
    f"{total_train:>8}"
    f"{total_val:>8}"
    f"{total_test:>8}"
)

print()


# ============================================================
# PERCENTAGES
# ============================================================

if total_source > 0:

    print("Actual split percentages:")

    print(
        f"  Train : {total_train / total_source * 100:.2f}%"
    )

    print(
        f"  Val   : {total_val / total_source * 100:.2f}%"
    )

    print(
        f"  Test  : {total_test / total_source * 100:.2f}%"
    )


# ============================================================
# FINAL CHECK
# ============================================================

if total_train + total_val + total_test != total_source:

    print()
    print("❌ ERROR: Split counts do not match source count!")

else:

    print()
    print("✅ Every source image was assigned exactly once.")

print()
print(f"Random seed : {RANDOM_SEED}")

print()
print("Output:")
print(OUTPUT_DIR.resolve())

print()
print("Raw dataset was NOT modified.")
print("Clean dataset was NOT modified.")

print()
print("=" * 60)
print("READY FOR DATASET VERIFICATION")
print("=" * 60)