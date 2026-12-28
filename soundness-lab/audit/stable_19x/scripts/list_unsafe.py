import json
d=json.load(open(r"C:\Users\Администратор\AppData\Local\Temp\opencode\stable_19x_unsafe.json",encoding="utf-8"))
for x in d:
    print(f"{x['since']} {x['file']}:{x['line']}  {x['sig']}")
