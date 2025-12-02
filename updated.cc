/*
 * Simulation: 3-Path Routing (Dynamic RIPv2) + Fragmentation + Link Failure
 *
 * CORRECTIONS APPLIED:
 * 1. Dynamic IP Retrieval (No hardcoded IP addresses).
 * 2. Extended Simulation Time (To allow full routing recovery).
 * 3. Detailed Trace Logs (To prove fragmentation and path switching).
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/netanim-module.h"
#include "ns3/flow-monitor-module.h"
#include "ns3/rip-helper.h"
#include "ns3/ipv4-list-routing-helper.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("ThreePathFinal");

// --- HELPER: Get Names for Nodes ---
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

// --- TRACE: Print when a packet is SENT ---
void TxTrace(std::string context, Ptr<const Packet> packet) {
    if (packet->GetSize() > 100) { 
        uint32_t nodeId = 0;
        size_t firstSlash = context.find("/NodeList/");
        if (firstSlash != std::string::npos) {
            size_t start = firstSlash + 10;
            size_t end = context.find("/", start);
            nodeId = std::stoi(context.substr(start, end - start));

            std::cout << "[Time: " << Simulator::Now().GetSeconds() << "s] "
                      << "Node " << nodeId << " (" << GetNodeName(nodeId) << ") "
                      << "SENDING Packet (" << packet->GetSize() << " bytes). ";

            if (packet->GetSize() == 2000) std::cout << "--> [ORIGINAL]";
            else if (packet->GetSize() < 650 && packet->GetSize() > 500) std::cout << "--> [FRAGMENT]";
            std::cout << std::endl;
        }
    }
}

// --- TRACE: Print when a packet is RECEIVED ---
void RxTrace(std::string context, Ptr<const Packet> packet) {
    if (packet->GetSize() > 100) {
        uint32_t nodeId = 0;
        size_t firstSlash = context.find("/NodeList/");
        if (firstSlash != std::string::npos) {
            size_t start = firstSlash + 10;
            size_t end = context.find("/", start);
            nodeId = std::stoi(context.substr(start, end - start));

            std::cout << "[Time: " << Simulator::Now().GetSeconds() << "s] "
                      << "Node " << nodeId << " (" << GetNodeName(nodeId) << ") "
                      << "RECEIVED Packet (" << packet->GetSize() << " bytes)." << std::endl;
        }
    }
}

// --- FUNCTION TO BREAK THE LINK ---
void TearDownLink(Ptr<Node> nodeA, Ptr<Node> nodeB, uint32_t interfaceA, uint32_t interfaceB) {
    std::cout << "\n\n[Time: " << Simulator::Now().GetSeconds() << "s] !!! ALERT: CABLE CUT DETECTED between " 
              << GetNodeName(nodeA->GetId()) << " and " << GetNodeName(nodeB->GetId()) << " !!!" << std::endl;
    std::cout << "!!! RIP PROTOCOL DETECTING FAILURE... (Expect packet loss during convergence) !!!\n" << std::endl;

    nodeA->GetObject<Ipv4>()->SetDown(interfaceA);
    nodeB->GetObject<Ipv4>()->SetDown(interfaceB);
}

int main(int argc, char *argv[])
{
    // 1. Create Nodes
    NodeContainer nodes;
    nodes.Create(8);

    // 2. Setup Links (Low MTU forces Fragmentation)
    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue("5Mbps"));
    p2p.SetChannelAttribute("Delay", StringValue("2ms"));
    p2p.SetDeviceAttribute("Mtu", UintegerValue(600)); 

    // 3. Install Devices (Capture all for PCAP)
    NetDeviceContainer allDevices;

    // Top Path (1 Hop)
    NetDeviceContainer d0d1 = p2p.Install(nodes.Get(0), nodes.Get(1)); allDevices.Add(d0d1);
    NetDeviceContainer topLinkDest = p2p.Install(nodes.Get(1), nodes.Get(7)); allDevices.Add(topLinkDest);

    // Middle Path (2 Hops)
    NetDeviceContainer d0d2 = p2p.Install(nodes.Get(0), nodes.Get(2)); allDevices.Add(d0d2);
    NetDeviceContainer d2d3 = p2p.Install(nodes.Get(2), nodes.Get(3)); allDevices.Add(d2d3);
    NetDeviceContainer d3d7 = p2p.Install(nodes.Get(3), nodes.Get(7)); allDevices.Add(d3d7);

    // Bottom Path (3 Hops)
    NetDeviceContainer d0d4 = p2p.Install(nodes.Get(0), nodes.Get(4)); allDevices.Add(d0d4);
    NetDeviceContainer d4d5 = p2p.Install(nodes.Get(4), nodes.Get(5)); allDevices.Add(d4d5);
    NetDeviceContainer d5d6 = p2p.Install(nodes.Get(5), nodes.Get(6)); allDevices.Add(d5d6);
    NetDeviceContainer d6d7 = p2p.Install(nodes.Get(6), nodes.Get(7)); allDevices.Add(d6d7);

    // 4. Install RIPv2 Routing
    RipHelper ripRouting;
    Ipv4ListRoutingHelper listRouting;
    listRouting.Add(ripRouting, 10); 
    InternetStackHelper internet;
    internet.SetRoutingHelper(listRouting);
    internet.Install(nodes);

    // 5. Assign IPs
    Ipv4AddressHelper ipv4;
    
    // Assign Subnets automatically
    ipv4.SetBase("10.1.1.0", "255.255.255.0"); ipv4.Assign(d0d1);
    ipv4.SetBase("10.1.2.0", "255.255.255.0"); 
    Ipv4InterfaceContainer destTopIp = ipv4.Assign(topLinkDest); // Capture Interface for Target IP

    ipv4.SetBase("10.1.3.0", "255.255.255.0"); ipv4.Assign(d0d2);
    ipv4.SetBase("10.1.4.0", "255.255.255.0"); ipv4.Assign(d2d3);
    ipv4.SetBase("10.1.5.0", "255.255.255.0"); ipv4.Assign(d3d7);

    ipv4.SetBase("10.1.6.0", "255.255.255.0"); ipv4.Assign(d0d4);
    ipv4.SetBase("10.1.7.0", "255.255.255.0"); ipv4.Assign(d4d5);
    ipv4.SetBase("10.1.8.0", "255.255.255.0"); ipv4.Assign(d5d6);
    ipv4.SetBase("10.1.9.0", "255.255.255.0"); ipv4.Assign(d6d7); 

    // 6. Applications
    uint16_t port = 9;
    
    // ** CORRECTION 1: Dynamic IP **
    // Instead of hardcoding "10.1.2.2", we pull it from the container.
    Ipv4Address destIp = destTopIp.GetAddress(1); 

    UdpEchoServerHelper server(port);
    ApplicationContainer serverApp = server.Install(nodes.Get(7));
    serverApp.Start(Seconds(1.0));
    serverApp.Stop(Seconds(80.0));

    UdpEchoClientHelper client(destIp, port);
    client.SetAttribute("MaxPackets", UintegerValue(1000));
    client.SetAttribute("Interval", TimeValue(Seconds(0.5)));
    client.SetAttribute("PacketSize", UintegerValue(2000)); 

    ApplicationContainer clientApp = client.Install(nodes.Get(0));
    clientApp.Start(Seconds(20.0));
    clientApp.Stop(Seconds(80.0));

    // 7. Schedule Failure
    Simulator::Schedule(Seconds(35.0), &TearDownLink, nodes.Get(0), nodes.Get(1), 1, 1);

    // 8. Outputs (Logs, NetAnim, PCAP)
    Config::Connect("/NodeList/*/DeviceList/*/$ns3::PointToPointNetDevice/MacTx", MakeCallback(&TxTrace));
    Config::Connect("/NodeList/*/DeviceList/*/$ns3::PointToPointNetDevice/MacRx", MakeCallback(&RxTrace));

    AnimationInterface anim("three-path-final.xml");
    anim.SetConstantPosition(nodes.Get(0), 10.0, 50.0);
    anim.SetConstantPosition(nodes.Get(7), 90.0, 50.0);
    anim.SetConstantPosition(nodes.Get(1), 50.0, 20.0);
    anim.SetConstantPosition(nodes.Get(2), 35.0, 50.0);
    anim.SetConstantPosition(nodes.Get(3), 65.0, 50.0);
    anim.SetConstantPosition(nodes.Get(4), 30.0, 80.0);
    anim.SetConstantPosition(nodes.Get(5), 50.0, 80.0);
    anim.SetConstantPosition(nodes.Get(6), 70.0, 80.0);
    
    anim.UpdateNodeDescription(nodes.Get(1), "Top (Fast)");
    anim.UpdateNodeDescription(nodes.Get(2), "Mid (Backup)");

    p2p.EnablePcap("three-path-final", allDevices);

    // 9. FlowMonitor
    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    Simulator::Stop(Seconds(80.0));
    Simulator::Run();

    // 10. Print Statistics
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
            std::cout << "  Avg Delay: " << flowStats.delaySum.GetSeconds() / flowStats.rxPackets * 1000 << " ms" << std::endl;
        }
    }

    Simulator::Destroy();
    return 0;
}