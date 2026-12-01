/* The titles' usual layout, plus what dl_iterate_phdr reports (ps5_dotnet.c). */
INCLUDE ps5-pie-unwind.ld
PROVIDE(__ps5_text_start = ADDR(.text));
PROVIDE(__ps5_image_end = ADDR(.bss) + SIZEOF(.bss));
