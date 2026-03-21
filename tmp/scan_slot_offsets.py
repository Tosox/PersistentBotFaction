from ghidra.program.model.scalar import Scalar

OFFSETS = [0x84, 0x94, 0x98, 0xB0, 0xB4, 0xB8, 0xBC, 0xC0]

listing = currentProgram.getListing()
fm = currentProgram.getFunctionManager()

for func in fm.getFunctions(True):
    hits = []
    inst_iter = listing.getInstructions(func.getBody(), True)
    while inst_iter.hasNext():
        inst = inst_iter.next()
        matched = set()
        for op_index in range(inst.getNumOperands()):
            for obj in inst.getOpObjects(op_index):
                if isinstance(obj, Scalar):
                    value = obj.getValue()
                    if value in OFFSETS:
                        matched.add(value)
        if matched:
            hits.append((inst.getAddress(), inst.toString(), sorted(matched)))
    if hits:
        print("%s @ %s" % (func.getName(), func.getEntryPoint()))
        seen = set()
        for addr, text, matched in hits:
            key = (str(addr), text)
            if key in seen:
                continue
            seen.add(key)
            offsets = ", ".join("0x%X" % v for v in matched)
            print("  %s : [%s] %s" % (addr, offsets, text))
        print("")
