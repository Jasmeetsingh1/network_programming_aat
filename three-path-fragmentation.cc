/*
 * Simulation: 3 Paths with Dynamic Link Failure
 *
 * Scenario:
 * 1. Source sends data to Destination.
 * 2. Initially, it takes the TOP PATH (Shortest: 1 Router).
 * 3. At Time=5.0s, the Link breaks.
 * 4. Traffic automatically REROUTES to the MIDDLE PATH (Next best: 2 Routers).
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/netanim-module.h"
#include "ns3/flow-monitor-module.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("ThreePathFailure");

// *** HELPER FUNCTION TO BREAK THE LINK ***
// This function turns off the network interface on both nodes
void TearDownLink(Ptr<Node> nodeA, Ptr<Node> nodeB, uint32_t interfaceA, uint32_t interfaceB)
{
    nodeA->GetObject<Ipv4>()->SetDown(interfaceA);
    nodeB->GetObject<Ipv4>()->SetDown(interfaceB);
}

int main(int argc, char *argv[])
{
    // 1. Create 8 Nodes
    NodeContainer nodes;
    nodes.Create(8);

    // 2. Setup Links (Low MTU for Fragmentation)
    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue("5Mbps"));
    p2p.SetChannelAttribute("Delay", StringValue("2ms"));
    p2p.SetDeviceAttribute("Mtu", UintegerValue(600));

    // 3. Create Network Devices
    NetDeviceContainer allDevices; // Store everything for PCAP

    // --- Path 1 (Top) ---
    // Source(n0) <-> Router1(n1) <-> Dest(n7)
    NetDeviceContainer d0d1 = p2p.Install(nodes.Get(0), nodes.Get(1));
    allDevices.Add(d0d1);
    NetDeviceContainer d1d7 = p2p.Install(nodes.Get(1), nodes.Get(7));
    allDevices.Add(d1d7);

    // --- Path 2 (Middle) ---
    // Source(n0) <-> Router2(n2) <-> Router3(n3) <-> Dest(n7)
    NetDeviceContainer d0d2 = p2p.Install(nodes.Get(0), nodes.Get(2));
    allDevices.Add(d0d2);
    NetDeviceContainer d2d3 = p2p.Install(nodes.Get(2), nodes.Get(3));
    allDevices.Add(d2d3);
    NetDeviceContainer d3d7 = p2p.Install(nodes.Get(3), nodes.Get(7));
    allDevices.Add(d3d7);

    // --- Path 3 (Bottom) ---
    // Source(n0) <-> R4 <-> R5 <-> R6 <-> Dest(n7)
    NetDeviceContainer d0d4 = p2p.Install(nodes.Get(0), nodes.Get(4));
    allDevices.Add(d0d4);
    NetDeviceContainer d4d5 = p2p.Install(nodes.Get(4), nodes.Get(5));
    allDevices.Add(d4d5);
    NetDeviceContainer d5d6 = p2p.Install(nodes.Get(5), nodes.Get(6));
    allDevices.Add(d5d6);
    NetDeviceContainer d6d7 = p2p.Install(nodes.Get(6), nodes.Get(7));
    allDevices.Add(d6d7);

    // 4. Install Internet Stack
    InternetStackHelper internet;
    internet.Install(nodes);

    // 5. Assign IP Addresses
    Ipv4AddressHelper ipv4;
    
    // Top
    ipv4.SetBase("10.1.1.0", "255.255.255.0"); ipv4.Assign(d0d1);
    ipv4.SetBase("10.1.2.0", "255.255.255.0"); ipv4.Assign(d1d7);
    
    // Middle
    ipv4.SetBase("10.1.3.0", "255.255.255.0"); ipv4.Assign(d0d2);
    ipv4.SetBase("10.1.4.0", "255.255.255.0"); ipv4.Assign(d2d3);
    ipv4.SetBase("10.1.5.0", "255.255.255.0"); ipv4.Assign(d3d7);
    
    // Bottom
    ipv4.SetBase("10.1.6.0", "255.255.255.0"); ipv4.Assign(d0d4);
    ipv4.SetBase("10.1.7.0", "255.255.255.0"); ipv4.Assign(d4d5);
    ipv4.SetBase("10.1.8.0", "255.255.255.0"); ipv4.Assign(d5d6);
    ipv4.SetBase("10.1.9.0", "255.255.255.0"); 
    Ipv4InterfaceContainer destInterface = ipv4.Assign(d6d7);

    // 6. Routing
    Ipv4GlobalRoutingHelper::PopulateRoutingTables();

    // 7. Applications
    uint16_t port = 9;
    Ipv4Address destIp = destInterface.GetAddress(1);

    UdpEchoServerHelper server(port);
    ApplicationContainer serverApp = server.Install(nodes.Get(7));
    serverApp.Start(Seconds(1.0));
    serverApp.Stop(Seconds(15.0)); // Run longer to see the switch

    UdpEchoClientHelper client(destIp, port);
    client.SetAttribute("MaxPackets", UintegerValue(100)); // Send many packets
    client.SetAttribute("Interval", TimeValue(Seconds(0.1))); // Fast stream
    client.SetAttribute("PacketSize", UintegerValue(2000)); 

    ApplicationContainer clientApp = client.Install(nodes.Get(0));
    clientApp.Start(Seconds(2.0));
    clientApp.Stop(Seconds(14.0));

    // *** THE MAGIC: LINK FAILURE ***
    // At 5.0s, break the link between Node 0 and Node 1 (Top Path)
    // Interface 1 is the first link we installed on Node 0
    Simulator::Schedule(Seconds(5.0), &TearDownLink, nodes.Get(0), nodes.Get(1), 1, 1);

    // At 5.1s, force Routers to check for new paths
    Simulator::Schedule(Seconds(5.1), &Ipv4GlobalRoutingHelper::RecomputeRoutingTables);

    // 8. Visuals
    AnimationInterface anim("three-path-failure.xml");
    
    // Coordinates (Same diagram as before)
    anim.SetConstantPosition(nodes.Get(0), 10.0, 50.0);
    anim.SetConstantPosition(nodes.Get(7), 90.0, 50.0);
    anim.SetConstantPosition(nodes.Get(1), 50.0, 20.0); // Top
    anim.SetConstantPosition(nodes.Get(2), 35.0, 50.0); // Mid
    anim.SetConstantPosition(nodes.Get(3), 65.0, 50.0); 
    anim.SetConstantPosition(nodes.Get(4), 30.0, 80.0); // Bot
    anim.SetConstantPosition(nodes.Get(5), 50.0, 80.0); 
    anim.SetConstantPosition(nodes.Get(6), 70.0, 80.0); 

    anim.UpdateNodeDescription(nodes.Get(1), "Path1(Breaks@5s)");
    anim.UpdateNodeDescription(nodes.Get(2), "Path2(Backup)");

    p2p.EnablePcap("three-path-failure", allDevices);
    
    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();
    Simulator::Stop(Seconds(15.0));

    Simulator::Run();

    // Stats
    monitor->CheckForLostPackets();
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());
    std::map<FlowId, FlowMonitor::FlowStats> stats = monitor->GetFlowStats();

    std::cout << std::endl << "--- FlowMonitor: Failure Analysis ---" << std::endl;
    for (auto const& [flowId, flowStats] : stats)
    {
        Ipv4FlowClassifier::FiveTuple t = classifier->FindFlow(flowId);
        std::cout << "Flow " << flowId << " (" << t.sourceAddress << " -> " << t.destinationAddress << ")" << std::endl;
        std::cout << "  Packets Sent: " << flowStats.txPackets << std::endl;
        std::cout << "  Packets Received: " << flowStats.rxPackets << std::endl;
        std::cout << "  Avg Delay: " << flowStats.delaySum.GetSeconds() / flowStats.rxPackets * 1000 << " ms" << std::endl;
    }

    Simulator::Destroy();
    return 0;
}