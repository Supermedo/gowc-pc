// SuperMedo GoW Collection decomp: export Ghidra pseudo-C for every function (reading aid only).
// args: <out dir>   -> <out dir>/<addr>.c per function, plus index.tsv (addr, name, size, callees)
//@category SuperMedo
import java.io.*;
import java.util.*;
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.app.decompiler.parallel.*;
import ghidra.program.model.listing.*;
import ghidra.util.task.TaskMonitor;

public class GowcExport extends GhidraScript {
    @Override
    public void run() throws Exception {
        File out = new File(getScriptArgs()[0]);
        out.mkdirs();
        List<Function> fns = new ArrayList<>();
        for (Function f : currentProgram.getFunctionManager().getFunctions(true)) fns.add(f);
        println("decompiling " + fns.size() + " functions");

        DecompileConfigurer cfg = d -> {
            DecompileOptions o = new DecompileOptions();
            o.grabFromProgram(currentProgram);
            o.setMaxPayloadMBytes(200);
            d.setOptions(o);
            d.toggleCCode(true);
            d.toggleSyntaxTree(false);
            d.setSimplificationStyle("decompile");
        };
        final int[] done = {0};
        DecompilerCallback<String> dcb = new DecompilerCallback<String>(currentProgram, cfg) {
            @Override
            public String process(DecompileResults r, TaskMonitor m) throws Exception {
                Function f = r.getFunction();
                String addr = String.format("%08x", f.getEntryPoint().getOffset());
                String body = r.getDecompiledFunction() != null ? r.getDecompiledFunction().getC()
                        : "/* decompile failed: " + r.getErrorMessage() + " */\n";
                try (Writer w = new OutputStreamWriter(new FileOutputStream(new File(out, addr + ".c")), "UTF-8")) {
                    w.write("// " + f.getName() + " @ " + addr + " size " + f.getBody().getNumAddresses() + "\n");
                    w.write(body);
                }
                synchronized (done) { if (++done[0] % 500 == 0) println("  " + done[0]); }
                StringBuilder callees = new StringBuilder();
                for (Function c : f.getCalledFunctions(m)) {
                    if (callees.length() > 0) callees.append(',');
                    callees.append(String.format("%08x", c.getEntryPoint().getOffset()));
                }
                return addr + "\t" + f.getName() + "\t" + f.getBody().getNumAddresses() + "\t" + callees;
            }
        };
        dcb.setTimeout(180);
        List<String> rows = ParallelDecompiler.decompileFunctions(dcb, fns, monitor);
        dcb.dispose();
        Collections.sort(rows);
        try (PrintWriter w = new PrintWriter(new File(out, "index.tsv"), "UTF-8")) {
            w.println("addr\tname\tsize\tcallees");
            for (String s : rows) if (s != null) w.println(s);
        }
        println("exported " + rows.size());
    }
}
