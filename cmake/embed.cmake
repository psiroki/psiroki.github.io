# Turns a file into a C array: cmake -DIN=<file> -DOUT=<file.c> -DNAME=<symbol> -P embed.cmake
# The array ends with an extra 0, so text can be used as a string. NAME_size doesn't count it.
file(READ ${IN} HEX_BYTES HEX)
string(LENGTH "${HEX_BYTES}" HEX_LENGTH)
math(EXPR SIZE "${HEX_LENGTH} / 2")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," BYTES "${HEX_BYTES}")
file(WRITE ${OUT} "const unsigned char ${NAME}[] = {${BYTES}0};\nconst unsigned ${NAME}_size = ${SIZE};\n")
