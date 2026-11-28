import sys
d = open(sys.argv[1], 'rb').read()
with open(sys.argv[2], 'w') as f:
    f.write('#include <stdint.h>\nconst uint8_t atlas_data[] = {\n')
    for i in range(0, len(d), 24):
        f.write(','.join(map(str, d[i:i+24])) + ',\n')
    f.write('};\nconst uint32_t atlas_size = %d;\n' % len(d))
