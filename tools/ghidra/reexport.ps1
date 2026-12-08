# SuperMedo GoW Collection decomp: re-run scripts on an analyzed Ghidra project (no re-analysis).
# usage: powershell -File tools\ghidra\reexport.ps1 gow1|gow2
param([string]$G)
$cfg = @{
  gow1 = @{ elf = 'GOW1.elf'; ts = '4fa968'; te = '504dd0' }
  gow2 = @{ elf = 'GOW2.elf'; ts = '539128'; te = '543190' }
}[$G]
$env:JAVA_HOME = 'C:\Program Files\Java\jdk-17'
$env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
$root = 'F:\gowc_pc'
Remove-Item -Recurse -Force "$root\work\$G\ghidra_c" -ErrorAction SilentlyContinue
& 'F:\tools\ghidra_11.0.3_PUBLIC\support\analyzeHeadless.bat' "$root\work\ghidra" $G `
  -process $cfg.elf -noanalysis -scriptPath "$root\tools\ghidra" `
  -preScript GowcToc.java $cfg.ts $cfg.te `
  -postScript GowcExport.java "$root\work\$G\ghidra_c" `
  -max-cpu 12 *> "$root\work\ghidra\$G-reexport.log"
Get-Content "$root\work\ghidra\$G-reexport.log" -Tail 6
