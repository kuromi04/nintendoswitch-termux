# Aliases para apps aceleradas por GPU en Termux:X11 + VirGL + MangoHud
# Nota: 'switch' es palabra reservada en fish, por eso usamos 'nswitch' y 'compound'
alias nswitch='compound-virgl'
alias nswitch-clean='compound-virgl --no-mangohud'
alias compound='compound-virgl'
alias obs-gpu='obs-virgl'
alias obs-fps='OBS_MANGOHUD=1 obs-virgl'
