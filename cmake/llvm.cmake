add_compile_options(
    -flto=full
)

add_link_options(
    -flto=full
    -fuse-ld=lld
)