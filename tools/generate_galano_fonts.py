import subprocess
import os

fonts_to_generate = [
    ("galano", "font/Galano Grotesque Semi Bold.otf"),
    ("galanoitalic", "font/Galano Grotesque Semi Bold Italic.otf")
]

sizes = [10, 12, 18, 28]
out_dir = "scratch/fonts_uncompressed"
os.makedirs(out_dir, exist_ok=True)

for prefix, font_file in fonts_to_generate:
    for sz in sizes:
        out_c = os.path.join(out_dir, f"{prefix}_{sz}.c")
        cmd = [
            "npx", "lv_font_conv",
            "--font", font_file,
            "--range", "0x20-0x7E",
            "--size", str(sz),
            "--bpp", "4",
            "--format", "lvgl",
            "--no-compress",
            "-o", out_c
        ]
        print(f"Generating {out_c} with --no-compress...")
        res = subprocess.run(cmd, shell=True)
        if res.returncode != 0:
            print(f"FAILED on {out_c}")
            exit(1)

print("All Galano raw uncompressed fonts generated successfully!")
