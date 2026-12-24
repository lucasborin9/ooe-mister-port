# build_module.sh: the OoE module (/src/ooe_module.so) in the ooe-mister-build container; its glue report is
# /src/ooemod-work/glue.txt
docker start ooe-mister-build >/dev/null
docker exec -e MODULE_CFLAGS="${MODULE_CFLAGS:-}" ooe-mister-build bash /port/tools/ooe_module/build_module.sh /src/nitrosdk-pc /src/ntrtwl-NitroSDK /src/ooemod-work /src/ooe_module.so 2>&1 | grep -E "error|FAILED|summary|stubs|Traceback|extra_patches|extra names|SystemExit|built" | sort | uniq -c | sort -rn | cut -c1-300 | head -30
