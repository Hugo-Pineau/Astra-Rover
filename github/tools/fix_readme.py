import io
p = r"C:\ALL\Cours\AERO 2\Rover\Documents Mistral\_work\q-otasign\firmware_c\README.md"
s = io.open(p, encoding="utf-8").read()
old = "anti_patinage` → `ok set <cle> <v>`"
new = "anti_patinage\\|ota_allow_unsigned` → `ok set <cle> <v>`"
if old in s:
    s = s.replace(old, new)
    io.open(p, "w", encoding="utf-8").write(s)
    print("ok: ligne set mise a jour")
else:
    print("pattern deja absent ou introuvable")
