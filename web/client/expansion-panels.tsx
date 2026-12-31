import type { ReactNode } from "react";
import {
  GameIcon,
  Info,
  Panel,
  StatusMark,
  Text,
  useMatchUI,
} from "./components";
import { ModuleRack, RackModule } from "./module-rack";
import type { Card, ManagedService, MatchView, Player } from "./view";

function List({
  rows,
  className = "compact-list",
}: {
  rows: ReactNode[];
  className?: string;
}) {
  return (
    <ul className={className}>
      {rows.map((row, index) => (
        <li key={index}>{row}</li>
      ))}
    </ul>
  );
}

function Cards({ items, empty }: { items: Card[]; empty: string }) {
  return items.length ? (
    <List
      rows={items.map(({ name, suit }) => (
        <Text>{name + " · " + suit}</Text>
      ))}
    />
  ) : (
    <p>{empty}</p>
  );
}

function Counts({ items }: { items: [string | number, string][] }) {
  return (
    <List
      className="public-counts"
      rows={items.map(([value, name]) => (
        <>
          <strong>{value}</strong>
          <Text>{" " + name}</Text>
        </>
      ))}
    />
  );
}

function ModuleLabel({ name, state = "" }: { name: string; state?: string }) {
  const { assets } = useMatchUI();
  return (
    <span className="faction-detail-row">
      <GameIcon image={assets.moduleImage(name)} />
      <Text>{name + state}</Text>
    </span>
  );
}

function Rack({ name, modules }: { name: string; modules: string[] }) {
  return (
    <div>
      <strong>{name}</strong>
      {modules.length ? (
        <List
          rows={modules.map((module) => (
            <ModuleLabel name={module} />
          ))}
        />
      ) : (
        <p>Empty</p>
      )}
    </div>
  );
}

function ManagedServiceTile({
  service,
  outage,
  hasTierQuota,
}: {
  service: ManagedService;
  hasTierQuota: boolean;
  outage: ManagedService["id"][];
}) {
  const { assets } = useMatchUI();
  const status = service.broken
    ? "Broken"
    : service.enabled
      ? service.used
        ? "Enabled · Used"
        : "Enabled"
      : "Not enabled";
  const icon = service.broken ? "×" : service.enabled ? "✓" : "○";
  return (
    <li
      className="managed-service"
      data-service={service.id}
      data-info-anchor=""
      data-enabled={String(service.enabled)}
      data-broken={service.broken || undefined}
    >
      <StatusMark className="service-status" name={status}>
        {icon}
      </StatusMark>
      <strong className="faction-text faction-aws">{service.name}</strong>
      <Info title={service.name}>
        {assets.managedServiceRules[service.name]}
      </Info>
      {service.broken ? (
        <small>{hasTierQuota ? "Broken" : "Broken · No tier quota left"}</small>
      ) : (
        outage.includes(service.id) && (
          <small className="muted">At risk of outage</small>
        )
      )}
    </li>
  );
}

export function ExpansionPanel({
  view,
  player,
  ownSheet = false,
}: {
  view: MatchView;
  player: Player;
  ownSheet?: boolean;
}) {
  const { assets } = useMatchUI();
  const { aws, att, botnet, swarm, scale, spacex, crowdstrike, bears } = view;
  const countTokens = (owner: string, name: string) =>
    view.nodes.reduce(
      (total, node) =>
        total +
        (node.tokens ?? []).filter(
          (token) => token.faction === owner && token.name.includes(name),
        ).length,
      0,
    );

  switch (player.faction) {
    case "AWS":
      return aws ? (
        <Panel heading="Private Cloud">
          <Counts
            items={[
              [aws.cloud, "processes in cloud"],
              [aws.quotas.join(" / "), "remaining tier quotas"],
            ]}
          />
          <h3 className="service-heading">
            <Text>Managed services</Text>
            <Info title="Managed service">
              {assets.expansionHelp["Managed service"]}
            </Info>
          </h3>
          {Object.entries(
            Object.groupBy(
              aws.catalog,
              ({ tier, reveals }) => `Tier ${tier} · Reveal ${reveals}`,
            ),
          ).map(([title, services]) => (
            <section className="managed-service-track" key={title}>
              <h4>{title}</h4>
              <ul className="managed-services">
                {services?.map((service) => (
                  <ManagedServiceTile
                    key={service.id}
                    service={service}
                    outage={aws.outage}
                    hasTierQuota={aws.quotas[service.tier - 1] > 0}
                  />
                ))}
              </ul>
            </section>
          ))}
          {aws.revealed.length > 0 && (
            <div>
              <h3>Revealed cards</h3>
              <Cards items={aws.revealed} empty="" />
            </div>
          )}
        </Panel>
      ) : null;
    case "AT&T":
      return att ? (
        <Panel heading="Carrier accounts">
          <List
            rows={["Data", "Transit", "Lease"].map(
              (name, i) => name + " · Cost " + att.prices[i],
            )}
          />
          <table>
            <thead>
              <tr>
                {["Faction", "Balance", "Committed", "Payments"].map(
                  (label) => (
                    <th scope="col" key={label}>
                      {label}
                    </th>
                  ),
                )}
              </tr>
            </thead>
            <tbody>
              {view.players.map((owner, index) => (
                <tr key={owner.seat}>
                  <th scope="row" className={assets.factionClass(owner)}>
                    <Text>{owner.faction}</Text>
                  </th>
                  {[att.balance, att.committed, att.payments].map(
                    (values, column) => (
                      <td key={column}>{values[index]}</td>
                    ),
                  )}
                </tr>
              ))}
            </tbody>
          </table>
          <Counts
            items={att.exchangeSupply.map((amount, i) => [
              amount,
              ["Compute Exchanges", "Storage Exchanges", "Network Exchanges"][
                i
              ] + " left",
            ])}
          />
          <h3>Public Data cards</h3>
          <Cards items={att.hand} empty="No public cards available." />
        </Panel>
      ) : null;
    case "Botnet":
      return botnet ? (
        <Panel heading="Payloads">
          <Counts items={[[botnet.supply, "Payloads in reserve"]]} />
          {ownSheet && botnet.ownSupply && (
            <Counts
              items={botnet.ownSupply.map((amount, i) => [
                amount,
                ["DDoS", "Lockout", "Blackmail", "Phishing"][i],
              ])}
            />
          )}
        </Panel>
      ) : null;
    case "AI Swarm":
      return swarm ? (
        <Panel heading="Objective and Model Rack">
          <p>
            <strong>
              <Text>{swarm.objective}</Text>
            </strong>
          </p>
          <Rack name="Command" modules={swarm.command} />
          <Rack name="Capacity" modules={swarm.capacity} />
          {swarm.pending.length > 0 && (
            <Rack name="Awaiting a rack choice" modules={swarm.pending} />
          )}
          {Boolean(swarm.roll) && <p>Overload roll · {swarm.roll}</p>}
          {Boolean(swarm.loot) && (
            <p>
              <Text>
                {"Loot available from " + view.players[swarm.loot - 1].faction}
              </Text>
            </p>
          )}
        </Panel>
      ) : null;
    case "Scale AI":
      return scale ? (
        <Panel heading="Workflow and Training Sets">
          <div className="expansion-columns">
            {scale.workflow.map((column, index) => (
              <section key={index}>
                <h3>
                  {["Move", "Battle then Extract", "Move or Curate"][index]}
                </h3>
                <List
                  rows={column.map((task) => (
                    <Text>{task.name + (task.used ? " · Used" : "")}</Text>
                  ))}
                />
              </section>
            ))}
          </div>
          <Counts
            items={scale.training.map((value, i) => [
              value,
              ["Text", "Image", "Audio"][i] + " training samples",
            ])}
          />
          <h3>Labeling Centers</h3>
          <List
            rows={scale.centers.map(
              (center) =>
                center.type +
                " · " +
                (center.site ? "Deployed" : "In reserve") +
                (center.reverse ? " · Reverse" : ""),
            )}
          />
          <h3>Data Samples</h3>
          <List
            rows={scale.samples
              .filter((sample) => sample.site && sample.value != null)
              .map((sample) => sample.type + " · Value " + sample.value)}
          />
        </Panel>
      ) : null;
    case "SpaceX":
      return spacex ? (
        <Panel heading="Constellation">
          <Cards
            items={spacex.constellation}
            empty="No Orbital cards have been discarded."
          />
          {ownSheet && (
            <p>
              {spacex.drawConstellation
                ? "Your next draw prefers the Constellation."
                : "Your draws use the regular Deck."}
            </p>
          )}
        </Panel>
      ) : null;
    case "CrowdStrike":
      return crowdstrike ? (
        <Panel heading="Endpoints and Reserves">
          <Counts
            items={[
              [crowdstrike.reserves, "processes in Reserves"],
              [countTokens("CrowdStrike", "Endpoint"), "Endpoints placed"],
            ]}
          />
          <h3>Cards in Review</h3>
          <Cards items={crowdstrike.review} empty="No cards awaiting Review." />
        </Panel>
      ) : null;
    case "Dancing Bears":
      return bears ? (
        <Panel heading="Cells, Arsenal, and Assets">
          <h3>Cells</h3>
          <ul className="bear-cells">
            {bears.cells.map((cell, index) => {
              const active = index + 1 === bears.active;
              return (
                <li key={cell.name} data-active={active || undefined}>
                  <div className="faction-detail-row">
                    <strong>
                      <Text>{cell.name}</Text>
                    </strong>
                    <Info title={cell.name}>{cell.ability}</Info>
                  </div>
                  <StatusMark
                    className="module-status"
                    name={active ? "Active" : cell.ready ? "Ready" : "Retired"}
                  >
                    {active ? "◆" : cell.ready ? "✓" : "×"}
                  </StatusMark>
                </li>
              );
            })}
          </ul>
          <ModuleRack
            name="Arsenal"
            className="bear-arsenal"
            tiles={bears.arsenal.map((module, index) => (
              <RackModule key={index} name={module.name} ready={module.ready} />
            ))}
          />
          <Counts
            items={[
              [bears.assets.length, "Assets"],
              [countTokens("Dancing Bears", "Persistence"), "Persistence"],
            ]}
          />
          <List
            rows={bears.assets.map((asset) => (
              <Text>{view.players[asset.owner - 1].faction}</Text>
            ))}
          />
        </Panel>
      ) : null;
    default:
      return null;
  }
}
