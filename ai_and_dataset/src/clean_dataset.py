from pathlib import Path
import hashlib
import shutil

ROOT = Path(__file__).resolve().parents[1]

RAW_DIR = ROOT / "data" / "raw" / "pepper_bell_leaf_disease"
CLEAN_DIR = ROOT / "data" / "processed" / "clean_dataset"

EXTENSIONS = {".jpg", ".jpeg", ".png"}


def sha256(path):
    h = hashlib.sha256()

    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)

    return h.hexdigest()


def main():

    print()
    print("===== AgriSense Corrected Dataset Cleaning =====")
    print()

    files = [
        p for p in RAW_DIR.rglob("*")
        if p.is_file() and p.suffix.lower() in EXTENSIONS
    ]

    print("Raw images found :", len(files))
    print()

    # ---------------------------------------------------------
    # STEP 1: Hash every image first
    # ---------------------------------------------------------

    groups = {}

    for path in files:

        image_hash = sha256(path)
        class_name = path.parent.name

        if image_hash not in groups:
            groups[image_hash] = []

        groups[image_hash].append((class_name, path))

    # ---------------------------------------------------------
    # STEP 2: Decide which image/class combinations to keep
    # ---------------------------------------------------------

    keep = []

    exact_duplicates = 0
    cross_class_conflicts = 0
    ambiguous_conflicts = 0

    for image_hash, items in groups.items():

        classes = {}

        for class_name, path in items:

            if class_name not in classes:
                classes[class_name] = []

            classes[class_name].append(path)

        # -----------------------------------------------------
        # Image exists in only one class
        # -----------------------------------------------------

        if len(classes) == 1:

            class_name = next(iter(classes))

            # Keep ONE copy only.
            keep.append((class_name, classes[class_name][0]))

            exact_duplicates += len(classes[class_name]) - 1

            continue

        # -----------------------------------------------------
        # Cross-class conflict
        # -----------------------------------------------------

        cross_class_conflicts += 1

        counts = {
            cls: len(paths)
            for cls, paths in classes.items()
        }

        max_count = max(counts.values())

        winners = [
            cls for cls, count in counts.items()
            if count == max_count
        ]

        # -----------------------------------------------------
        # Clear majority
        # -----------------------------------------------------

        if len(winners) == 1:

            winner = winners[0]

            print(
                f"KEEP majority: {winner} | "
                f"hash={image_hash[:12]}..."
            )

            keep.append(
                (winner, classes[winner][0])
            )

            # All remaining copies are duplicates/conflicts.
            for cls, paths in classes.items():

                if cls == winner:
                    exact_duplicates += len(paths) - 1

                else:
                    exact_duplicates += len(paths)

        # -----------------------------------------------------
        # Equal labels = ambiguous
        # -----------------------------------------------------

        else:

            ambiguous_conflicts += 1

            print(
                f"SKIP ambiguous conflict | "
                f"hash={image_hash[:12]}..."
            )

            for cls, paths in classes.items():

                print(
                    f"  {cls}: {len(paths)} image(s)"
                )

    # ---------------------------------------------------------
    # STEP 3: Create clean dataset
    # ---------------------------------------------------------

    CLEAN_DIR.mkdir(parents=True, exist_ok=True)

    copied = 0

    for class_name, source in keep:

        destination_dir = CLEAN_DIR / class_name
        destination_dir.mkdir(
            parents=True,
            exist_ok=True
        )

        destination = destination_dir / source.name

        # Handle filename collision.
        counter = 1

        while destination.exists():

            destination = (
                destination_dir
                / f"{source.stem}_{counter}{source.suffix}"
            )

            counter += 1

        shutil.copy2(source, destination)

        copied += 1

    # ---------------------------------------------------------
    # SUMMARY
    # ---------------------------------------------------------

    print()
    print("===== CLEANING COMPLETE =====")
    print()

    print("Raw images              :", len(files))
    print("Images copied           :", copied)
    print("Exact duplicate copies  :", exact_duplicates)
    print("Cross-class conflicts   :", cross_class_conflicts)
    print("Ambiguous conflicts     :", ambiguous_conflicts)

    print()
    print("Clean dataset:")
    print(CLEAN_DIR)

    print()
    print("Raw dataset was NOT modified.")
    print()


if __name__ == "__main__":
    main()