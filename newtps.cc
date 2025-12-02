/*
 * Simulation: 3-Path Routing with Link Failure & Fragmentation & ALL OUTPUTS
 *
 * Scenario:
 * 1. Time 2.0s: Send Packet 1. It chooses TOP PATH (Shortest).
 * 2. Time 5.0s: BREAK the Top Path (Simulate Cable Cut).
 * 3. Time 7.0s: Send Packet 2. Routing Protocol forces it to MIDDLE PATH.
 *
 * OUTPUTS:
 * 1. Console Logs (Live packet tracing)
 * 2. NetAnim XML
 * 3. Wireshark PCAP
 * 4. FlowMonitor Statistics
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/netanim-module.h"
#include "ns3/flow-monitor-module.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("ThreePathDynamic");

// --- TRACE FUNCTIONS (For Console Logs) ---
std::string GetNodeName(uint32_t id) {
    if (id == 0) return "Source";
    if (id == 7) return "Destination";
    if (id == 1) return "R1 (Top)";
    if (id == 2) return "R2 (Mid)";
    if (id == 3) return "R3 (Mid)";
    if (id == 4) return "R4 (Bot)";
    if (id == 5) return "R5 (Bot)";
    if (id == 6) return "R6 (Bot)";
    return "Unknown";
}

void TxTrace(std::string context, Ptr<const Packet> packet) {
    if (packet->GetSize() > 100) { 
        uint32_t nodeId = 0;
        size_t firstSlash = context.find("/NodeList/");
        if (firstSlash != std::string::npos) {
            size_t start = firstSlash + 10;
            size_t end = context.find("/", start);
            std::string idStr = context.substr(start, end - start);
            nodeId = std::stoi(idStr);

            std::cout << "[Time: " << Simulator::Now().GetSeconds() << "s] "
                      << "Node " << nodeId << " (" << GetNodeName(nodeId) << ") "
                      << "SENDING Packet (" << packet->GetSize() << " bytes). ";

            if (packet->GetSize() == 2000) std::cout << "--> [ORIGINAL]";
            else if (packet->GetSize() < 650 && packet->GetSize() > 500) std::cout << "--> [FRAGMENT]";
            std::cout << std::endl;
        }
    }
}

void RxTrace(std::string context, Ptr<const Packet> packet) {
    if (packet->GetSize() > 100) {
        uint32_t nodeId = 0;
        size_t firstSlash = context.find("/NodeList/");
        if (firstSlash != std::string::npos) {
            size_t start = firstSlash + 10;
            size_t end = context.find("/", start);
            std::string idStr = context.substr(start, end - start);
            nodeId = std::stoi(idStr);

            std::cout << "[Time: " << Simulator::Now().GetSeconds() << "s] "
                      << "Node " << nodeId << " (" << GetNodeName(nodeId) << ") "
                      << "RECEIVED Packet (" << packet->GetSize() << " bytes)." << std::endl;
        }
    }
}

// *** HELPER: BREAK THE LINK ***
void TearDownLink(Ptr<Node> nodeA, Ptr<Node> nodeB, uint32_t interfaceA, uint32_t interfaceB) {
    std::cout << "\n!!! ALERT: CABLE CUT DETECTED between " << GetNodeName(nodeA->GetId()) 
              << " and " << GetNodeName(nodeB->GetId()) << " !!!" << std::endl;
    std::cout << "!!! ROUTING PROTOCOL IS RE-CALCULATING PATHS... !!!\n" << std::endl;

    nodeA->GetObject<Ipv4>()->SetDown(interfaceA);
    nodeB->GetObject<Ipv4>()->SetDown(interfaceB);

    // Force Global Routing to calculate new paths
    Ipv4GlobalRoutingHelper::RecomputeRoutingTables();
}

int main(int argc, char *argv[])
{
    // 1. Create Nodes
    NodeContainer nodes;
    nodes.Create(8);
    
    // Path 1 (Top) - 1 Hop
    NodeContainer p1_1 = NodeContainer(nodes.Get(0), nodes.Get(1)); 
    NodeContainer p1_2 = NodeContainer(nodes.Get(1), nodes.Get(7)); 

    // Path 2 (Middle) - 2 Hops
    NodeContainer p2_1 = NodeContainer(nodes.Get(0), nodes.Get(2));
    NodeContainer p2_2 = NodeContainer(nodes.Get(2), nodes.Get(3));
    NodeContainer p2_3 = NodeContainer(nodes.Get(3), nodes.Get(7));

    // Path 3 (Bottom) - 3 Hops
    NodeContainer p3_1 = NodeContainer(nodes.Get(0), nodes.Get(4));
    NodeContainer p3_2 = NodeContainer(nodes.Get(4), nodes.Get(5));
    NodeContainer p3_3 = NodeContainer(nodes.Get(5), nodes.Get(6));
    NodeContainer p3_4 = NodeContainer(nodes.Get(6), nodes.Get(7));

    // 2. Links & Fragmentation
    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue("5Mbps"));
    p2p.SetChannelAttribute("Delay", StringValue("2ms"));
    p2p.SetDeviceAttribute("Mtu", UintegerValue(600)); // FORCE FRAGMENTATION

    // Install Devices & Capture them for PCAP (FIX FOR SIGABRT)
    NetDeviceContainer allDevices;

    NetDeviceContainer d_p1_1 = p2p.Install(p1_1); allDevices.Add(d_p1_1);
    NetDeviceContainer d_p1_2 = p2p.Install(p1_2); allDevices.Add(d_p1_2);
    
    NetDeviceContainer d_p2_1 = p2p.Install(p2_1); allDevices.Add(d_p2_1);
    NetDeviceContainer d_p2_2 = p2p.Install(p2_2); allDevices.Add(d_p2_2);
    NetDeviceContainer d_p2_3 = p2p.Install(p2_3); allDevices.Add(d_p2_3);

    NetDeviceContainer d_p3_1 = p2p.Install(p3_1); allDevices.Add(d_p3_1);
    NetDeviceContainer d_p3_2 = p2p.Install(p3_2); allDevices.Add(d_p3_2);
    NetDeviceContainer d_p3_3 = p2p.Install(p3_3); allDevices.Add(d_p3_3);
    NetDeviceContainer d_p3_4 = p2p.Install(p3_4); allDevices.Add(d_p3_4);

    // 3. Internet Stack
    InternetStackHelper internet;
    internet.Install(nodes);

    // 4. IP Addresses
    Ipv4AddressHelper ipv4;
    // Top
    ipv4.SetBase("10.1.1.0", "255.255.255.0"); ipv4.Assign(d_p1_1);
    ipv4.SetBase("10.1.2.0", "255.255.255.0"); ipv4.Assign(d_p1_2);
    
    // Middle
    ipv4.SetBase("10.1.3.0", "255.255.255.0"); ipv4.Assign(d_p2_1);
    ipv4.SetBase("10.1.4.0", "255.255.255.0"); ipv4.Assign(d_p2_2);
    ipv4.SetBase("10.1.5.0", "255.255.255.0"); ipv4.Assign(d_p2_3);

    // Bottom (Must assign these to avoid crashes!)
    ipv4.SetBase("10.1.6.0", "255.255.255.0"); ipv4.Assign(d_p3_1);
    ipv4.SetBase("10.1.7.0", "255.255.255.0"); ipv4.Assign(d_p3_2);
    ipv4.SetBase("10.1.8.0", "255.255.255.0"); ipv4.Assign(d_p3_3);
    ipv4.SetBase("10.1.9.0", "255.255.255.0"); ipv4.Assign(d_p3_4); // Dest is on this link

    Ipv4GlobalRoutingHelper::PopulateRoutingTables();

    // 5. Applications
    uint16_t port = 9;
    // Dest is Node 7. Its IP on the top link is 10.1.2.2.
    // Its IP on the middle link is 10.1.5.2.
    // Its IP on the bottom link is 10.1.9.2.
    // We target the TOP link IP initially.
    Ipv4Address destIp = Ipv4Address("10.1.2.2"); 

    UdpEchoServerHelper server(port);
    ApplicationContainer serverApp = server.Install(nodes.Get(7));
    serverApp.Start(Seconds(1.0));
    serverApp.Stop(Seconds(15.0));

    // Client: Send Packet 1 at 2.0s
    UdpEchoClientHelper client(destIp, port);
    client.SetAttribute("MaxPackets", UintegerValue(1)); 
    client.SetAttribute("PacketSize", UintegerValue(2000)); 
    
    ApplicationContainer clientApp1 = client.Install(nodes.Get(0));
    clientApp1.Start(Seconds(2.0)); // FIRST PACKET

    // Client: Send Packet 2 at 7.0s (After the break)
    ApplicationContainer clientApp2 = client.Install(nodes.Get(0));
    clientApp2.Start(Seconds(7.0)); // SECOND PACKET

    // 6. SCHEDULE THE LINK FAILURE at 5.0 seconds
    Simulator::Schedule(Seconds(5.0), &TearDownLink, nodes.Get(0), nodes.Get(1), 1, 1);

    // 7. Trace Hooks (Console Logs)
    Config::Connect("/NodeList/*/DeviceList/*/$ns3::PointToPointNetDevice/MacTx", MakeCallback(&TxTrace));
    Config::Connect("/NodeList/*/DeviceList/*/$ns3::PointToPointNetDevice/MacRx", MakeCallback(&RxTrace));

    // 8. NetAnim
    AnimationInterface anim("three-path-dynamic.xml");
    anim.SetConstantPosition(nodes.Get(0), 10.0, 50.0); // Source
    anim.SetConstantPosition(nodes.Get(7), 90.0, 50.0); // Dest
    anim.SetConstantPosition(nodes.Get(1), 50.0, 20.0); // Top
    anim.SetConstantPosition(nodes.Get(2), 35.0, 50.0); // Mid 1
    anim.SetConstantPosition(nodes.Get(3), 65.0, 50.0); // Mid 2
    anim.SetConstantPosition(nodes.Get(4), 30.0, 80.0); // Bot 1
    anim.SetConstantPosition(nodes.Get(5), 50.0, 80.0); // Bot 2
    anim.SetConstantPosition(nodes.Get(6), 70.0, 80.0); // Bot 3
    
    anim.UpdateNodeDescription(nodes.Get(1), "Top Path (Fast)");
    anim.UpdateNodeDescription(nodes.Get(2), "Mid Path (Backup)");

    // 9. Wireshark (PCAP)
    p2p.EnablePcap("three-path-dynamic", allDevices);

    // 10. FlowMonitor (Stats)
    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    Simulator::Stop(Seconds(12.0));
    Simulator::Run();

    // *** PRINT FLOW MONITOR STATS ***
    monitor->CheckForLostPackets();
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());
    std::map<FlowId, FlowMonitor::FlowStats> stats = monitor->GetFlowStats();

    std::cout << std::endl << "--- FlowMonitor Statistics ---" << std::endl;
    for (auto const& [flowId, flowStats] : stats)
    {
        Ipv4FlowClassifier::FiveTuple t = classifier->FindFlow(flowId);
        std::cout << "Flow " << flowId << " (" << t.sourceAddress << " -> " << t.destinationAddress << ")" << std::endl;
        std::cout << "  Packets Sent: " << flowStats.txPackets << std::endl;
        std::cout << "  Packets Received: " << flowStats.rxPackets << std::endl;
        if (flowStats.rxPackets > 0) {
            std::cout << "  Delay: " << flowStats.delaySum.GetSeconds() / flowStats.rxPackets * 1000 << " ms" << std::endl;
        }
    }

    Simulator::Destroy();
    return 0;
}