# 常用命令。编译环境见 matching/random/README.md。
default:
    @just --list

test:
    python3 -I -m unittest discover -s matching -v

smoke:
    python3 -I matching/smoke.py

verify:
    python3 -I matching/project.py verify

inventory:
    python3 -I matching/project.py inventory

compare left right:
    python3 -I matching/project.py compare {{quote(left)}} {{quote(right)}}

check-exe candidate:
    python3 -I matching/project.py check-exe {{quote(candidate)}}

reproduce:
    python3 -I matching/reproduce.py

# 比较链接时优化后的运行库与插件函数。
random:
    python3 -I matching/functions.py

# 仅比较原来的六个运行库函数。
random-crt:
    python3 -I matching/functions.py --crt-only
