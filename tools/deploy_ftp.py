#!/usr/bin/env python3
"""
Deploy 1-clique do Fenix.xex para o Xbox 360 via FTP.
Configure as variáveis de ambiente ou passe os argumentos:
  FENIX_XBOX_IP=192.168.x.x FENIX_FTP_USER=fenix FENIX_FTP_PASS=sua_senha python3 tools/deploy_ftp.py
"""

import ftplib
import os
import sys
from pathlib import Path

XBOX_IP = os.environ.get("FENIX_XBOX_IP", "")
XBOX_PORT = int(os.environ.get("FENIX_FTP_PORT", "21"))
XBOX_USER = os.environ.get("FENIX_FTP_USER", "fenix")
XBOX_PASS = os.environ.get("FENIX_FTP_PASS", "fenix")
REMOTE_DIR = "/Hdd1/Fenix"


def main() -> int:
    if not XBOX_IP:
        print("[ERRO] Defina o IP do Xbox 360 na variável FENIX_XBOX_IP.")
        print("Exemplo: FENIX_XBOX_IP=192.168.1.100 python3 tools/deploy_ftp.py")
        return 1

    xex_path = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "build" / "Fenix.xex"
    if not xex_path.exists():
        print(f"[ERRO] Arquivo não encontrado: {xex_path}")
        print("Compile o Fenix.xex primeiro com o Xbox 360 SDK (XEDK) e tente novamente.")
        return 1

    print(f"Conectando ao Xbox 360 ({XBOX_IP}:{XBOX_PORT})...")
    with ftplib.FTP() as ftp:
        ftp.connect(XBOX_IP, XBOX_PORT, timeout=10)
        ftp.login(XBOX_USER, XBOX_PASS)

        try:
            ftp.mkd(REMOTE_DIR)
        except ftplib.error_perm:
            pass

        ftp.cwd(REMOTE_DIR)
        with xex_path.open("rb") as f:
            print(f"Enviando {xex_path.name} -> {REMOTE_DIR}/{xex_path.name} ...")
            ftp.storbinary(f"STOR {xex_path.name}", f)

    print("Deploy concluído! Abra Hdd1:\\Fenix\\Fenix.xex no console para testar.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
