"""Run independent C++ ViT training jobs and plot test accuracy by epoch count."""

import argparse
from pathlib import Path
import re
import subprocess

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt


# python plot_vit_accuracy.py ./cifar-10-batches-bin --epochs 1 2 3 5


def test_accuracy(executable, dataset, epochs):
    result = subprocess.run(
        [str(executable), str(dataset), str(epochs)],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    print(result.stdout, end="", flush=True)
    if result.returncode:
        raise RuntimeError(f"ViT exited with code {result.returncode} at {epochs} epochs.")
    match = re.search(
        r"^Test accuracy\s+([0-9]+(?:\.[0-9]+)?)\s*%",
        result.stdout,
        re.MULTILINE,
    )
    if match is None:
        raise RuntimeError(f"No 'Test accuracy' line found for {epochs} epochs.")
    return float(match.group(1))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dataset", type=Path, help="Extracted cifar-10-batches-bin directory")
    parser.add_argument("--exe", type=Path, default=Path("./vit"), help="Compiled C++ program")
    parser.add_argument("--epochs", type=int, nargs="+", default=[1, 2, 3, 5])
    parser.add_argument("--output", type=Path, default=Path("vit_test_accuracy.png"))
    args = parser.parse_args()

    epoch_counts = sorted(set(args.epochs))
    if epoch_counts[0] < 1:
        parser.error("--epochs requires positive integers")
    if not args.exe.is_file():
        parser.error(f"Executable not found: {args.exe}")
    if not args.dataset.is_dir():
        parser.error(f"Dataset directory not found: {args.dataset}")

    accuracies = []
    try:
        for epochs in epoch_counts:
            print(f"\nTraining from scratch for {epochs} epoch(s)", flush=True)
            accuracies.append(test_accuracy(args.exe.resolve(), args.dataset.resolve(), epochs))
    except (OSError, RuntimeError) as error:
        parser.exit(1, f"{error}\n")

    fig, ax = plt.subplots(figsize=(7, 4), layout="constrained")
    ax.plot(epoch_counts, accuracies, marker="o")
    ax.set_xlabel("Training epochs")
    ax.set_ylabel("Test accuracy (%)")
    ax.set_xticks(epoch_counts)
    ax.set_ylim(0, 100)
    ax.grid(alpha=0.3)
    fig.savefig(args.output, dpi=160)
    plt.close(fig)
    print(f"\nSaved {args.output}")


if __name__ == "__main__":
    main()

