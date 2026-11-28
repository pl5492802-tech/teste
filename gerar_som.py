# transforma uma gravacao (.bin: 16 bits, mono, 24 kHz) em um vetor C
# uso: gerar_som.py entrada.bin saida.c nome
import struct
import sys
d = open(sys.argv[1], 'rb').read()
a = struct.unpack('<%dh' % (len(d) // 2), d)
with open(sys.argv[2], 'w') as f:
    f.write('const short %s_dados[] = {\n' % sys.argv[3])
    for i in range(0, len(a), 16):
        f.write(','.join(map(str, a[i:i+16])) + ',\n')
    f.write('};\nconst int %s_n = %d;\n' % (sys.argv[3], len(a)))
