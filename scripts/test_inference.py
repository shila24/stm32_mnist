#!/usr/bin/env python3
"""
STM32 MNIST Inference Test and Logging Script
"""

import argparse
import glob
import json
import os
import sys
import time
from datetime import datetime
from pathlib import Path

import numpy as np
import serial


def load_mnist_samples(n_samples: int = 10, data_dir: str = "training/data"):
    """Load random MNIST test samples"""
    try:
        import torch
        from torchvision import datasets, transforms
    except ImportError:
        print("Error: PyTorch not installed. Install with: pip install torch torchvision")
        sys.exit(1)

    transform = transforms.Compose([
        transforms.ToTensor(),
        transforms.Normalize((0.1307,), (0.3081,)),
    ])

    test_dataset = datasets.MNIST(
        data_dir, train=False, download=True, transform=transform
    )

    indices = np.random.choice(len(test_dataset), n_samples, replace=False)
    samples = []

    for idx in indices:
        image, label = test_dataset[idx]
        flat_image = image.view(-1).numpy()
        samples.append((flat_image, label))

    return samples


def connect_device(port: str, baudrate: int = 115200, timeout: float = 2.0):
    """Connect to STM32 device using PING/PONG"""
    print(f"Connecting to {port}...")
    ser = serial.Serial(port, baudrate, timeout=timeout)
    time.sleep(0.5)

    # Flush buffers
    ser.reset_input_buffer()
    ser.reset_output_buffer()

    # Verify connection with PING/PONG
    print("Testing connection with PING...")
    ser.write(b"PING\n")
    response = ser.readline().decode(errors='ignore').strip()

    if response != "PONG":
        print(f"Connection failed. Expected 'PONG', got '{response}'")
        ser.close()
        return None

    print("Connected successfully!")
    return ser


def get_device_info(ser: serial.Serial) -> str:
    """Get device information"""
    ser.write(b"INFO\n")
    response = ser.readline().decode().strip()
    return response


def run_inference(ser: serial.Serial, input_data: np.ndarray) -> dict:
    """Run inference on device"""
    # Format input as comma-separated values
    data_str = ",".join(f"{v:.6f}" for v in input_data)
    cmd = f"INFER {data_str}\n"

    ser.write(cmd.encode())
    response = ser.readline().decode().strip()

    if response.startswith("OK:INFER:"):
        # Parse response: OK:INFER:action=X,conf=Y,time_us=Z
        parts = response.split(":")[2]
        result = {}
        for item in parts.split(","):
            key, value = item.split("=")
            if key == "action":
                result[key] = int(value)
            elif key == "conf":
                result[key] = float(value)
            elif key == "time_us":
                result[key] = int(value)
        return result
    else:
        return {"error": response}


def run_benchmark(ser: serial.Serial, iterations: int = 100) -> dict:
    """Run benchmark on device"""
    cmd = f"BENCH {iterations}\n"
    ser.write(cmd.encode())
    response = ser.readline().decode().strip()

    if response.startswith("OK:BENCH:"):
        parts = response.split(":")[2]
        result = {}
        for item in parts.split(","):
            key, value = item.split("=")
            result[key] = int(value)
        return result
    else:
        return {"error": response}


def run_test(
    port: str,
    n_samples: int = 10,
    log_file: str = None,
    run_bench: bool = True,
    json_output: bool = False,
):
    """Run inference test and log results"""
    # Connect to device
    ser = connect_device(port)
    if ser is None:
        return False

    # Prepare log
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    if log_file is None:
        ext = ".json" if json_output else ".txt"
        log_file = f"logs/inference_log_{timestamp}{ext}"

    Path(log_file).parent.mkdir(parents=True, exist_ok=True)

    results = []

    try:
        # Get device info
        info = get_device_info(ser)
        print(f"Device info: {info}")

        # Parse device info (handle values with brackets like conv=[8,16])
        device_info = {}
        if info.startswith("OK:INFO:"):
            info_str = info.split(":")[2]
            # Use regex to handle key=value pairs (including bracketed values)
            import re
            for match in re.finditer(r'(\w+)=(\[[^\]]*\]|[^,]+)', info_str):
                device_info[match.group(1)] = match.group(2)

        # Load test samples
        print(f"\nLoading {n_samples} MNIST test samples...")
        samples = load_mnist_samples(n_samples)

        # Run inference tests
        print("\nRunning inference tests...")
        correct = 0
        total_time = 0

        for i, (image, label) in enumerate(samples):
            result = run_inference(ser, image)

            if "error" in result:
                print(f"  [{i + 1}/{n_samples}] Error: {result['error']}")
                continue

            pred = result["action"]
            conf = result["conf"]
            time_us = result["time_us"]

            is_correct = pred == label
            if is_correct:
                correct += 1
            total_time += time_us

            status = "OK" if is_correct else "NG"
            print(
                f"  [{i + 1}/{n_samples}] Label={label}, Pred={pred}, "
                f"Conf={conf:.4f}, Time={time_us}us [{status}]"
            )

            results.append({
                "index": i,
                "label": int(label),
                "prediction": pred,
                "confidence": conf,
                "time_us": time_us,
                "correct": is_correct,
            })

        accuracy = correct / len(samples) if samples else 0
        avg_time = total_time / len(samples) if samples else 0

        print("\n=== Results ===")
        print(f"Accuracy: {correct}/{len(samples)} ({accuracy * 100:.1f}%)")
        print(f"Average inference time: {avg_time:.1f} us")

        # Run benchmark
        bench_result = None
        if run_bench:
            print("\nRunning benchmark (100 iterations)...")
            bench_result = run_benchmark(ser, 100)
            if "error" not in bench_result:
                print(
                    f"Benchmark: {bench_result['iterations']} iterations, "
                    f"avg {bench_result['avg_us']} us"
                )

        # Write log file
        if json_output:
            # JSON format
            output_data = {
                "timestamp": timestamp,
                "device": device_info,
                "config": {
                    "samples": n_samples,
                    "port": port,
                },
                "results": results,
                "summary": {
                    "total": len(samples),
                    "correct": correct,
                    "accuracy": accuracy,
                    "avg_time_us": avg_time,
                },
            }
            if bench_result and "error" not in bench_result:
                output_data["benchmark"] = bench_result

            with open(log_file, "w") as f:
                json.dump(output_data, f, indent=2)
        else:
            # Text format
            with open(log_file, "w") as f:
                f.write("MNIST Inference Test Log\n")
                f.write("========================\n\n")
                f.write(f"Timestamp: {timestamp}\n")
                f.write(f"Device: {info}\n")
                f.write(f"Samples: {n_samples}\n\n")

                f.write("Results:\n")
                f.write("-" * 60 + "\n")
                for r in results:
                    status = "OK" if r["correct"] else "NG"
                    f.write(
                        f"[{r['index'] + 1:3d}] Label={r['label']}, "
                        f"Pred={r['prediction']}, "
                        f"Conf={r['confidence']:.4f}, "
                        f"Time={r['time_us']}us [{status}]\n"
                    )

                f.write("-" * 60 + "\n\n")
                f.write("Summary:\n")
                f.write(f"  Accuracy: {correct}/{len(samples)} ({accuracy * 100:.1f}%)\n")
                f.write(f"  Average time: {avg_time:.1f} us\n")

                if bench_result and "error" not in bench_result:
                    f.write("\nBenchmark:\n")
                    f.write(f"  Iterations: {bench_result['iterations']}\n")
                    f.write(f"  Average time: {bench_result['avg_us']} us\n")

        print(f"\nLog saved to: {log_file}")
        return True

    except Exception as e:
        print(f"Error: {e}")
        return False

    finally:
        ser.close()


def main():
    """Main entry point"""
    parser = argparse.ArgumentParser(
        description="STM32 MNIST Inference Test and Logging"
    )
    parser.add_argument(
        "--port",
        "-p",
        default="/dev/tty.usbmodem*",
        help="Serial port (default: /dev/tty.usbmodem* for macOS)",
    )
    parser.add_argument(
        "--samples",
        "-n",
        type=int,
        default=10,
        help="Number of test samples (default: 10)",
    )
    parser.add_argument(
        "--log",
        "-l",
        type=str,
        default=None,
        help="Log file path (default: logs/inference_log_TIMESTAMP.txt)",
    )
    parser.add_argument(
        "--no-bench",
        action="store_true",
        help="Skip benchmark",
    )
    parser.add_argument(
        "--json",
        action="store_true",
        help="Output results in JSON format",
    )

    args = parser.parse_args()

    # Handle glob pattern for port
    port = args.port
    if "*" in port:
        ports = glob.glob(port)
        if not ports:
            print(f"No serial port found matching: {port}")
            print("Available ports:")
            if sys.platform == "darwin":
                os.system("ls /dev/tty.usb* 2>/dev/null || echo 'No USB ports found'")
            else:
                os.system(
                    "ls /dev/ttyACM* /dev/ttyUSB* 2>/dev/null || echo 'No USB ports found'"
                )
            sys.exit(1)
        port = ports[0]
        print(f"Using port: {port}")

    success = run_test(
        port=port,
        n_samples=args.samples,
        log_file=args.log,
        run_bench=not args.no_bench,
        json_output=args.json,
    )

    sys.exit(0 if success else 1)


if __name__ == "__main__":
    main()
