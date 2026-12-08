// SuperMedo GoW Collection decomp: Ghidra pre-analysis setup for a PS3 game ELF.
// args: <work dir with functions.tsv> <toc hex> <toc section start hex> <toc section end hex>
// - sets r2 = TOC over all executable memory (decompiler resolves TOC loads)
// - makes the TOC section read-only so the decompiler folds TOC slots to constants
// - creates every function from functions.tsv with our names (import stubs get their library names)
//@category SuperMedo
import java.io.*;
import java.math.BigInteger;
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.program.model.address.*;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.symbol.SourceType;

public class GowcPre extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] a = getScriptArgs();
        File work = new File(a[0]);
        long toc = Long.parseLong(a[1], 16), tocS = Long.parseLong(a[2], 16), tocE = Long.parseLong(a[3], 16);
        AddressSpace sp = currentProgram.getAddressFactory().getDefaultAddressSpace();
        Memory mem = currentProgram.getMemory();

        // read-only TOC block
        Address ts = sp.getAddress(tocS), te = sp.getAddress(tocE);
        MemoryBlock b = mem.getBlock(ts);
        if (!b.getStart().equals(ts)) { mem.split(b, ts); b = mem.getBlock(ts); }
        if (b.getEnd().compareTo(te) > 0) mem.split(b, te);
        b = mem.getBlock(ts);
        b.setName("toc");
        b.setWrite(false);
        println("toc block " + b.getStart() + "-" + b.getEnd());

        Register r2 = currentProgram.getRegister("r2");
        ProgramContext ctx = currentProgram.getProgramContext();
        for (MemoryBlock m : mem.getBlocks())
            if (m.isExecute()) ctx.setValue(r2, m.getStart(), m.getEnd(), BigInteger.valueOf(toc));

        BufferedReader rd = new BufferedReader(new FileReader(new File(work, "functions.tsv")));
        rd.readLine();
        String line; int n = 0;
        AddressSet all = new AddressSet();
        java.util.List<String[]> rows = new java.util.ArrayList<>();
        while ((line = rd.readLine()) != null) {
            String[] f = line.split("\t");
            rows.add(f);
            all.add(sp.getAddress(Long.parseLong(f[0], 16)));
        }
        rd.close();
        DisassembleCommand dc = new DisassembleCommand(all, null, true);
        dc.applyTo(currentProgram, monitor);
        for (String[] f : rows) {
            Address s = sp.getAddress(Long.parseLong(f[0], 16));
            Address e = sp.getAddress(Long.parseLong(f[1], 16) - 1);
            Function fn = getFunctionAt(s);
            if (fn == null) {
                try {
                    fn = createFunction(s, f[4]);
                } catch (Exception ex) { fn = null; }
            }
            if (fn != null && f[3].equals("import")) fn.setName(f[4], SourceType.USER_DEFINED);
            else if (fn != null && fn.getName().startsWith("FUN_")) fn.setName(f[4], SourceType.ANALYSIS);
            if (fn != null) n++;
        }
        println("functions created: " + n + " / " + rows.size());
    }
}
