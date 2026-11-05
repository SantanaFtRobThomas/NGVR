// Prints every reference to each given address, with the referencing function. Run through tools/ghidra_decompile.sh's
// analyzeHeadless line with -postScript Fo4Xrefs.java ADDRESS...
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

public class Fo4Xrefs extends GhidraScript {
	@Override
	protected void run() throws Exception {
		for (String text : getScriptArgs()) {
			Address address = toAddr(text);
			println("=== references to " + text);
			ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(address);
			int count = 0;
			while (refs.hasNext() && count < 200) {
				Reference ref = refs.next();
				Function function = getFunctionContaining(ref.getFromAddress());
				println(ref.getFromAddress() + " " + ref.getReferenceType() + (function == null ? "" : " in " + function.getName() + " at " + function.getEntryPoint()));
				count++;
			}
		}
	}
}
