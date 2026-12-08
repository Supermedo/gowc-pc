# SuperMedo GoW Collection decomp: import + analyze + export pseudo-C with headless Ghidra.
# usage: powershell -File tools\ghidra\run_ghidra.ps1 gow1|gow2
param([string]$G)
$cfg = @{
  gow1 = @{ elf = 'GOW1.elf'; toc = '502968'; ts = '4fa968'; te = '504dd0' }
  gow2 = @{ elf = 'GOW2.elf'; toc = '541128'; ts = '539128'; te = '543190' }
  gamesel = @{ elf = 'GAMESEL.elf'; toc = '2b8588'; ts = '2b0588'; te = '2b4de0' }
}[$G]
$env:JAVA_HOME = 'C:\Program Files\Java\jdk-17'
$env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
$root = 'F:\gowc_pc'
New-Item -ItemType Directory -Force "$root\work\ghidra" | Out-Null
& 'F:\tools\ghidra_11.0.3_PUBLIC\support\analyzeHeadless.bat' "$root\work\ghidra" $G -overwrite `
  -import "$root\work\bin\$($cfg.elf)" -processor 'PowerPC:BE:64:64-32addr' -cspec default `
  -scriptPath "$root\tools\ghidra" `
  -preScript GowcPre.java "$root\work\$G" $cfg.toc $cfg.ts $cfg.te `
  -postScript GowcExport.java "$root\work\$G\ghidra_c" `
  -max-cpu 12 *> "$root\work\ghidra\$G.log"
Get-Content "$root\work\ghidra\$G.log" -Tail 8
