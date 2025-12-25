#!/usr/bin/env python3
"""
TFLite -> C変換（C/C++両対応、正しいファイル配置）

使用方法:
    python converter/tflite_to_c.py [--model MODEL_PATH] [--output-dir DIR]
"""

import argparse
from pathlib import Path

HEADER_TEMPLATE = '''/**
 * @file nn_model_data.h
 * @brief Auto-generated TFLite model data
 * @note このファイルは自動生成されます。直接編集しないでください。
 */

#ifndef NN_MODEL_DATA_H
#define NN_MODEL_DATA_H

#include <stdint.h>

/* C/C++ 両対応アライメント */
#if defined(__cplusplus)
  #define NN_ALIGNAS(x) alignas(x)
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
  #include <stdalign.h>
  #define NN_ALIGNAS(x) _Alignas(x)
#elif defined(__GNUC__) || defined(__clang__)
  #define NN_ALIGNAS(x) __attribute__((aligned(x)))
#else
  #define NN_ALIGNAS(x)
#endif

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief TFLiteモデルデータ（バイト配列）
 */
extern const unsigned char g_nn_model_data[];

/**
 * @brief TFLiteモデルデータのサイズ（バイト）
 */
extern const unsigned int g_nn_model_data_len;

#ifdef __cplusplus
}
#endif

#endif /* NN_MODEL_DATA_H */
'''

SOURCE_TEMPLATE = '''/**
 * @file nn_model_data.c
 * @brief Auto-generated TFLite model data
 * @note このファイルは自動生成されます。直接編集しないでください。
 */

#include "nn_model_data.h"

/* 16バイトアライメントでモデルデータを配置 */
NN_ALIGNAS(16) const unsigned char g_nn_model_data[] = {
%s
};

const unsigned int g_nn_model_data_len = %d;
'''


def convert_tflite_to_c(tflite_path: Path, include_dir: Path, src_dir: Path) -> None:
    """
    TFLiteモデルをCソースファイルに変換

    Args:
        tflite_path: 入力TFLiteモデルファイルパス
        include_dir: ヘッダファイル出力ディレクトリ
        src_dir: ソースファイル出力ディレクトリ
    """
    if not tflite_path.exists():
        print(f"Error: Model file not found: {tflite_path}")
        print("Please train a model first or provide a valid model path.")
        return

    # モデルデータ読み込み
    data = tflite_path.read_bytes()

    # バイト配列を16進数文字列に変換（12バイトずつ）
    lines = []
    for i in range(0, len(data), 12):
        chunk = data[i:i+12]
        hex_str = ', '.join(f'0x{b:02x}' for b in chunk)
        lines.append('    ' + hex_str + ',')

    # ディレクトリ作成
    include_dir.mkdir(parents=True, exist_ok=True)
    src_dir.mkdir(parents=True, exist_ok=True)

    # ファイル出力
    header_path = include_dir / 'nn_model_data.h'
    source_path = src_dir / 'nn_model_data.c'

    header_path.write_text(HEADER_TEMPLATE)
    source_path.write_text(SOURCE_TEMPLATE % ('\n'.join(lines), len(data)))

    print(f"Generated: {header_path}")
    print(f"Generated: {source_path}")
    print(f"Model size: {len(data)} bytes ({len(data)/1024:.2f} KB)")


def main():
    parser = argparse.ArgumentParser(
        description='Convert TFLite model to C source files'
    )
    parser.add_argument(
        '--model', '-m',
        type=Path,
        default=Path('models/model.tflite'),
        help='Input TFLite model path (default: models/model.tflite)'
    )
    parser.add_argument(
        '--include-dir',
        type=Path,
        default=Path('../firmware/app/include'),
        help='Output directory for header file'
    )
    parser.add_argument(
        '--src-dir',
        type=Path,
        default=Path('../firmware/app/src'),
        help='Output directory for source file'
    )

    args = parser.parse_args()

    print("=== TFLite to C Converter ===")
    print(f"Input:  {args.model}")
    print(f"Header: {args.include_dir}")
    print(f"Source: {args.src_dir}")
    print()

    convert_tflite_to_c(args.model, args.include_dir, args.src_dir)


if __name__ == "__main__":
    main()
