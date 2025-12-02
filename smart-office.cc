/*
 * This script simulates a "Smart Multi-Office File Distribution System"
 * based on the user's project description.
 *
 * Network Topology (CSMA LAN):
 *
 * n0 (Sender, 10.1.1.1)
 * |
 * +----------+----------+----------+----------+
 * |          |          |          |          |
 * n1 (Recv)  n2 (Idle)  n3 (Recv)  n4 (Idle)
 * 10.1.1.2   10.1.1.3   10.1.1.4   10.1.1.5
 *
 * UPDATED LOGIC:
 * - n0 (Head Office) runs BulkSend (Sender) to push reports to branches.
 * - n1 & n3 (Branches) run PacketSink (Receiver) to accept reports.
 * - n2 & n4 (Branches) are inactive.
 */

#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/internet-module.h"
#include "ns3/ipv4-global-routing-helper.h"
#include "ns3/network-module.h"
#include "ns3/csma-module.h"            // For the LAN topology
#include "ns3/flow-monitor-module.h"    // For performance analysis
#include "ns3/netanim-module.h"         // For the animator

#include <fstream>
#include <iostream>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("SmartMultiOfficeTcp");

int
main(int argc, char* argv[])
{
    // Enable logging for this script
    // LogComponentEnable("SmartMultiOfficeTcp", LOG_LEVEL_INFO);

    CommandLine cmd(__FILE__);
    cmd.Parse(argc, argv);

    NS_LOG_INFO("Creating the network nodes...");
    // Create 5 nodes: n0 (Head Office), n1-n4 (Branches)
    NodeContainer nodes;
    nodes.Create(5);

    NS_LOG_INFO("Configuring the CSMA channel (LAN)...");
    // Connect all nodes using a CSMA channel (simulating a LAN)
    CsmaHelper csma;
    csma.SetChannelAttribute("DataRate", StringValue("10Mbps"));
    csma.SetChannelAttribute("Delay", TimeValue(MilliSeconds(2)));

    NetDeviceContainer devices = csma.Install(nodes);

    NS_LOG_INFO("Installing the Internet (TCP/IP) stack...");
    InternetStackHelper stack;
    stack.Install(nodes);

    NS_LOG_INFO("Assigning IP addresses...");
    // Assign IP addresses from the 10.1.1.0 subnet
    Ipv4AddressHelper address;
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces = address.Assign(devices);

    // (Optional) Populate routing tables
    Ipv4GlobalRoutingHelper::PopulateRoutingTables();

    ///////////////////////////////////////////////////////////////////////////
    // Configure Applications (UPDATED: Head Office Sends to Branches)
    ///////////////////////////////////////////////////////////////////////////

    uint16_t port = 8080;

    // --- Step 1: Set up Receivers (Branches n1 & n3) ---
    // Install PacketSink on n1 and n3 so they are ready to receive the report.
    PacketSinkHelper sinkHelper("ns3::TcpSocketFactory",
                                InetSocketAddress(Ipv4Address::GetAny(), port));
    
    ApplicationContainer branchApps;
    branchApps.Add(sinkHelper.Install(nodes.Get(1))); // Branch 1 listens
    branchApps.Add(sinkHelper.Install(nodes.Get(3))); // Branch 3 listens
    
    branchApps.Start(Seconds(0.0)); // Start listening immediately
    branchApps.Stop(Seconds(20.0));

    // --- Step 2: Set up Sender (Head Office n0) ---
    // We need n0 to send to n1, AND n0 to send to n3.
    
    // Sender 1: Head Office -> Branch 1 (10.1.1.2)
    Address target1(InetSocketAddress(interfaces.GetAddress(1), port));
    BulkSendHelper sender1("ns3::TcpSocketFactory", target1);
    sender1.SetAttribute("MaxBytes", UintegerValue(0)); // Unlimited data
    
    ApplicationContainer officeApp1 = sender1.Install(nodes.Get(0)); // Install on n0
    officeApp1.Start(Seconds(1.0)); // Start sending at 1s
    officeApp1.Stop(Seconds(20.0));

    // Sender 2: Head Office -> Branch 3 (10.1.1.4)
    Address target2(InetSocketAddress(interfaces.GetAddress(3), port));
    BulkSendHelper sender2("ns3::TcpSocketFactory", target2);
    sender2.SetAttribute("MaxBytes", UintegerValue(0)); // Unlimited data

    ApplicationContainer officeApp2 = sender2.Install(nodes.Get(0)); // Install on n0
    officeApp2.Start(Seconds(1.0)); // Start sending at 1s
    officeApp2.Stop(Seconds(20.0));

    // --- Inactive Nodes (n2, n4) ---
    // No PacketSink installed, so they cannot receive the file.
    // No BulkSend installed, so they cannot request the file.

    ///////////////////////////////////////////////////////////////////////////
    // Monitoring & Tracing
    ///////////////////////////////////////////////////////////////////////////

    NS_LOG_INFO("Enabling monitors and traces...");
    // Enable FlowMonitor to measure throughput, loss, etc.
    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    // Enable PCAP tracing on all nodes for Wireshark analysis
    csma.EnablePcapAll("smart-office");

    // Enable NetAnim (Animator)
    AnimationInterface anim("smart-office-animation.xml");
    // Set node positions for a clear visual layout
    anim.SetConstantPosition(nodes.Get(0), 10.0, 50.0); // n0 (Head Office)
    anim.SetConstantPosition(nodes.Get(1), 30.0, 30.0); // n1
    anim.SetConstantPosition(nodes.Get(2), 30.0, 50.0); // n2
    anim.SetConstantPosition(nodes.Get(3), 30.0, 70.0); // n3
    anim.SetConstantPosition(nodes.Get(4), 30.0, 90.0); // n4
    
    // Updated Descriptions to match new logic
    anim.UpdateNodeDescription(nodes.Get(0), "Head-Office (Sender)");
    anim.UpdateNodeDescription(nodes.Get(1), "Branch-1 (Receiver)");
    anim.UpdateNodeDescription(nodes.Get(2), "Branch-2 (Inactive)");
    anim.UpdateNodeDescription(nodes.Get(3), "Branch-3 (Receiver)");
    anim.UpdateNodeDescription(nodes.Get(4), "Branch-4 (Inactive)");

    ///////////////////////////////////////////////////////////////////////////
    // Run Simulation
    ///////////////////////////////////////////////////////////////////////////
    NS_LOG_INFO("Running simulation...");
    Simulator::Stop(Seconds(21.0)); // Run for 21s (just after apps stop at 20s)
    Simulator::Run();

    // --- Process FlowMonitor Output ---
    monitor->CheckForLostPackets();
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());
    std::map<FlowId, FlowMonitor::FlowStats> stats = monitor->GetFlowStats();

    std::cout << std::endl << "--- FlowMonitor Statistics ---" << std::endl;
    for (auto const& [flowId, flowStats] : stats)
    {
        Ipv4FlowClassifier::FiveTuple t = classifier->FindFlow(flowId);
        std::cout << "Flow ID: " << flowId << " (" << t.sourceAddress << " -> " << t.destinationAddress << ")" <<std::endl;
        std::cout << "  Tx Packets: " << flowStats.txPackets << std::endl;
        std::cout << "  Rx Packets: " << flowStats.rxPackets << std::endl;
        // Calculate loss based on Tx/Rx packets
        double lossRatio = (flowStats.txPackets > 0) ? (double)(flowStats.txPackets - flowStats.rxPackets) / flowStats.txPackets : 0.0;
        std::cout << "  Packet Loss Ratio: " << lossRatio * 100 << " %" << std::endl;
        // Calculate throughput
        double throughput = flowStats.rxBytes * 8.0 / (flowStats.timeLastRxPacket.GetSeconds() - flowStats.timeFirstTxPacket.GetSeconds()) / 1000000;
        std::cout << "  Throughput: " << throughput << " Mbps" << std::endl;
    }
    std::cout << "----------------------------------" << std::endl;

    NS_LOG_INFO("Simulation finished.");
    Simulator::Destroy();
    return 0;
}