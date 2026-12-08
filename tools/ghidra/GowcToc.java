// SuperMedo GoW Collection decomp: mark every TOC slot as a constant 32-bit pointer so the decompiler
// folds "r2 + off" loads into the global they point at.
// args: <toc section start hex> <toc section end hex>
//@category SuperMedo
import ghidra.app.script.GhidraScript;
import ghidra.docking.settings.Settings;
import ghidra.program.model.address.*;
import ghidra.program.model.data.*;
import ghidra.program.model.listing.*;

public class GowcToc extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] a = getScriptArgs();
        AddressSpace sp = currentProgram.getAddressFactory().getDefaultAddressSpace();
        Address ts = sp.getAddress(Long.parseLong(a[0], 16)), te = sp.getAddress(Long.parseLong(a[1], 16));
        Listing listing = currentProgram.getListing();
        DataType ptr = new Pointer32DataType();
        int n = 0;
        for (Address p = ts; p.compareTo(te) < 0; p = p.add(4)) {
            listing.clearCodeUnits(p, p.add(3), false);
            Data d = listing.createData(p, ptr);
            MutabilitySettingsDefinition.DEF.setChoice(d, MutabilitySettingsDefinition.CONSTANT);
            n++;
        }
        println("toc constant pointers: " + n);
    }
}
