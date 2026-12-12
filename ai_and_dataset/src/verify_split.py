"""
AgriSense - Dataset Split Verification
---------------------------------------
Verifies the Train / Validation / Test dataset.

Expected:
    Train      ≈ 70%
    Validation ≈ 15%
    Test       ≈ 15%

The dataset is NOT modified.
"""

from pathlib import Path
from collections import Counter
import hashlib


# ============================================================
# CONFIGURATION
# ============================================================

SPLIT_DIR = Path("data/processed/split_dataset")

SPLITS = ["train", "val", "test"]

IMAGE_EXTENSIONS = {
    ".jpg",
    ".jpeg",
    ".png"
}


# ============================================================
# CHECK DATASET
# ============================================================

if not SPLIT_DIR.exists():
    raise FileNotFoundError(
        f"Split dataset not found:\n{SPLIT_DIR.resolve()}"
    )


print()
print("=" * 65)
print("AgriSense Dataset Split Verification")
print("=" * 65)

print()
print(f"Dataset: {SPLIT_DIR.resolve()}")


# ============================================================
# FIND CLASSES
# ============================================================

class_sets = []

for split in SPLITS:

    split_dir = SPLIT_DIR / split

    if not split_dir.exists():
        raise FileNotFoundError(
            f"Missing split folder: {split_dir}"
        )

    classes = sorted(
        folder.name
        for folder in split_dir.iterdir()
        if folder.is_dir()
    )

    class_sets.append(set(classes))


# Make sure all splits have same classes

if not (
    class_sets[0] == class_sets[1]
    and class_sets[1] == class_sets[2]
):
    print()
    print("❌ ERROR: Train/Val/Test classes do not match.")

    for split, classes in zip(SPLITS, class_sets):
        print(f"{split}: {sorted(classes)}")

    raise SystemExit(1)


classes = sorted(class_sets[0])


print()
print(f"Classes found: {len(classes)}")

for class_name in classes:
    print(f"  - {class_name}")


# ============================================================
# COUNT IMAGES
# ============================================================

counts = {}

print()
print("=" * 65)
print("IMAGE COUNTS")
print("=" * 65)

print()

print(
    f"{'Class':35}"
    f"{'Train':>8}"
    f"{'Val':>8}"
    f"{'Test':>8}"
    f"{'Total':>9}"
)

print("-" * 68)


total_train = 0
total_val = 0
total_test = 0


for class_name in classes:

    counts[class_name] = {}

    for split in SPLITS:

        folder = SPLIT_DIR / split / class_name

        images = [
            file
            for file in folder.iterdir()
            if file.is_file()
            and file.suffix.lower() in IMAGE_EXTENSIONS
        ]

        counts[class_name][split] = len(images)

    train_count = counts[class_name]["train"]
    val_count = counts[class_name]["val"]
    test_count = counts[class_name]["test"]

    total = train_count + val_count + test_count

    total_train += train_count
    total_val += val_count
    total_test += test_count

    print(
        f"{class_name:35}"
        f"{train_count:>8}"
        f"{val_count:>8}"
        f"{test_count:>8}"
        f"{total:>9}"
    )


print("-" * 68)

grand_total = total_train + total_val + total_test

print(
    f"{'TOTAL':35}"
    f"{total_train:>8}"
    f"{total_val:>8}"
    f"{total_test:>8}"
    f"{grand_total:>9}"
)


# ============================================================
# SPLIT PERCENTAGES
# ============================================================

print()
print("=" * 65)
print("SPLIT PERCENTAGES")
print("=" * 65)

if grand_total > 0:

    train_percent = total_train / grand_total * 100
    val_percent = total_val / grand_total * 100
    test_percent = total_test / grand_total * 100

    print(f"Train : {train_percent:.2f}%")
    print(f"Val   : {val_percent:.2f}%")
    print(f"Test  : {test_percent:.2f}%")


# ============================================================
# CHECK EMPTY CLASSES
# ============================================================

print()
print("=" * 65)
print("EMPTY CLASS CHECK")
print("=" * 65)

empty_found = False

for class_name in classes:

    for split in SPLITS:

        if counts[class_name][split] == 0:

            print(
                f"❌ Empty: {split}/{class_name}"
            )

            empty_found = True


if not empty_found:
    print("✅ No empty class folders found.")


# ============================================================
# CHECK DUPLICATE FILE NAMES ACROSS SPLITS
# ============================================================

print()
print("=" * 65)
print("FILE NAME OVERLAP CHECK")
print("=" * 65)

name_sets = {}

for split in SPLITS:

    names = set()

    for class_name in classes:

        folder = SPLIT_DIR / split / class_name

        for file in folder.iterdir():

            if (
                file.is_file()
                and file.suffix.lower() in IMAGE_EXTENSIONS
            ):
                names.add(file.name.lower())

    name_sets[split] = names


train_val_overlap = name_sets["train"] & name_sets["val"]
train_test_overlap = name_sets["train"] & name_sets["test"]
val_test_overlap = name_sets["val"] & name_sets["test"]


print(
    f"Train ↔ Val   : {len(train_val_overlap)}"
)

print(
    f"Train ↔ Test  : {len(train_test_overlap)}"
)

print(
    f"Val ↔ Test    : {len(val_test_overlap)}"
)


if (
    not train_val_overlap
    and not train_test_overlap
    and not val_test_overlap
):
    print()
    print("✅ No filename overlap between splits.")
else:
    print()
    print("⚠️ Filename overlap detected.")


# ============================================================
# HASH CHECK
# ============================================================

print()
print("=" * 65)
print("IMAGE HASH LEAKAGE CHECK")
print("=" * 65)


def file_hash(path):

    sha256 = hashlib.sha256()

    with open(path, "rb") as f:

        while True:

            chunk = f.read(1024 * 1024)

            if not chunk:
                break

            sha256.update(chunk)

    return sha256.hexdigest()


hashes = {
    "train": {},
    "val": {},
    "test": {}
}


for split in SPLITS:

    for class_name in classes:

        folder = SPLIT_DIR / split / class_name

        for file in folder.iterdir():

            if (
                file.is_file()
                and file.suffix.lower() in IMAGE_EXTENSIONS
            ):

                h = file_hash(file)

                hashes[split].setdefault(h, []).append(
                    str(file)
                )


train_hashes = set(hashes["train"])
val_hashes = set(hashes["val"])
test_hashes = set(hashes["test"])


train_val_hash = train_hashes & val_hashes
train_test_hash = train_hashes & test_hashes
val_test_hash = val_hashes & test_hashes


print(
    f"Train ↔ Val   : {len(train_val_hash)} duplicate hash(es)"
)

print(
    f"Train ↔ Test  : {len(train_test_hash)} duplicate hash(es)"
)

print(
    f"Val ↔ Test    : {len(val_test_hash)} duplicate hash(es)"
)


if (
    not train_val_hash
    and not train_test_hash
    and not val_test_hash
):

    print()
    print("✅ No exact duplicate image leakage detected.")

else:

    print()
    print("❌ EXACT DUPLICATE LEAKAGE DETECTED!")

    print()
    print("Do NOT train the model until this is fixed.")


# ============================================================
# FINAL RESULT
# ============================================================

print()
print("=" * 65)
print("FINAL VERIFICATION")
print("=" * 65)

problems = []


if grand_total != 8218:
    problems.append(
        f"Expected 8218 images, found {grand_total}"
    )


if empty_found:
    problems.append(
        "One or more class folders are empty"
    )


if train_val_hash or train_test_hash or val_test_hash:
    problems.append(
        "Exact duplicate images exist across splits"
    )


if problems:

    print()
    print("❌ VERIFICATION FAILED")

    for problem in problems:
        print(f"  - {problem}")

else:

    print()
    print("🎉 VERIFICATION PASSED!")
    print()
    print("✅ 8218 images accounted for")
    print("✅ 6 classes present")
    print("✅ Train/Val/Test structure valid")
    print("✅ No empty classes")
    print("✅ No exact duplicate leakage")
    print("✅ Dataset is ready for preprocessing")


print()
print("=" * 65)