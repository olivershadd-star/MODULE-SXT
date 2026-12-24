# Range les presets Surge choisis (liste.tsv) dans une archive zip, rangée ensuite dans le programme.
# python zipper.py <libs/surge/resources/data> <liste.tsv> <archive.zip>
import os, sys, zipfile
src, lst, out = sys.argv[1:4]
os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
n = 0
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    z.write(lst, "liste.tsv")
    for line in open(lst, encoding="utf-8"):
        line = line.rstrip("\r\n")
        if line.startswith("#") or not line.strip():
            continue
        f = line.split("\t")
        if len(f) < 4:
            continue
        z.write(os.path.join(src, f[3]), f[3])
        n += 1
print("Presets Surge ranges dans l'archive :", n)
