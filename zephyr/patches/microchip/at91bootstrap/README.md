# at91bootstrap for the SAMA7D65 Curiosity Pro

`boot.bin` is a prebuilt [at91bootstrap](https://github.com/linux4sam/at91bootstrap) v4.0.14
image for the SAMA7D65 Curiosity Pro (`sama7d65_cpro`). Copy it to the root of an SD card with a
single FAT32 partition, next to `zephyr.bin`. The boot ROM starts it from the card; it initializes
DDR memory and loads `zephyr.bin` from the same card to `0x60000000`.

The image is built from `sama7d65_curiosity_prosd1_zephyr_defconfig` and wrapped with the boot
header that the SAMA7D65 boot ROM requires. It doesn't depend on the application, so the same
file works for every Zephyr build.

SHA-256: `042b94181de0946a7a182918e26342b6e755b2fcdbb5c60ad2b491eb10939f2d`

## Rebuild the image

Build at91bootstrap with the Zephyr SDK's Arm toolchain on Linux, then add the boot header with
[SAM-BA](https://github.com/atmelcorp/sam-ba/releases) 3.9.1 or later:

```bash
git clone --branch v4.0.14 --depth 1 https://github.com/linux4sam/at91bootstrap.git
cd at91bootstrap
cp <path-to-this-directory>/sama7d65_curiosity_prosd1_zephyr_defconfig configs/
make sama7d65_curiosity_prosd1_zephyr_defconfig
make CROSS_COMPILE=$HOME/zephyr-sdk-1.0.1/gnu/arm-zephyr-eabi/bin/arm-zephyr-eabi-
sam-ba -u gen_image:sama7d65:build/binaries/at91bootstrap.bin:boot.bin::
```

Use the `boot.bin` that SAM-BA writes. The build also creates `build/binaries/boot.bin`, which
has no header, so the boot ROM ignores it. A rebuilt image differs from this one only in its
build timestamp and header checksum.

## License

at91bootstrap is distributed under the MIT License. See `LICENSE-at91bootstrap.txt`.
