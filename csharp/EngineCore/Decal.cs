using System;

namespace Synmer.EngineCore
{
    public sealed class Decal
    {
        public UInt32 Entity { get; }
        public Decal(UInt32 entity) { Entity = entity; }
    }
}
