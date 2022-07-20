import { html, css, LitElement } from 'lit'
import {customElement} from 'lit/decorators.js';

import {Client} from './inspector/Client';

import './elements/tab-navigation.js';
import './views/view-connection'

@customElement('app-inspector')
export class InspectorShell extends LitElement {

    constructor(){
        super();
        let search = window.location.search
        const args = new URLSearchParams(search);

        const connect = args.get("connect");
        if(connect != null){
            console.log("Starting connection with " + connect);
            Client.connect(connect);
        }
        
    }

    static styles = css`
        :host{
            flex: 1;
            flex-grow:1;
        }
        #root{
            position:relative;
            width:100%;
            height:100%;
            display:flex;
            justify-content: flex-start;
            align-items: center;
            flex-direction: column;
        }
        .row {
            display:flex;
            flex-direction:row;
            width: 100%;
            justify-content: center;
        }
        .row.main{
            height:100%
        }
        main{
            flex-grow:1;
            width: 100%;
            position: relative;
        }
    `

    connectedCallback(){
        super.connectedCallback();
    }

    firstUpdated(changedProperties){
      super.firstUpdated(changedProperties)
      if(Client.type() == "wasm"){
        this.shadowRoot.querySelectorAll("inspector-tab")[1].classList.add("active");
      }else{
        this.shadowRoot.querySelectorAll("inspector-tab")[0].classList.add("active");
      }
    }

    render() {
        return html` 
        <div id="root">
            <div class="row">
                <pill-toggle id="connection-btn">Connection</pill-toggle>
                <tab-navigation target="main">
                    <inspector-tab tag="view-shell">🐚 Console</inspector-tab>
                    <inspector-tab  tag="view-logs">📑 Logs</inspector-tab>
                    <inspector-tab  tag="view-network" command="fetch_network">📡 Network Inspector</inspector-tab>
                    <inspector-tab  tag="view-ui" command="view_tree">✨ QML Inspector</inspector-tab>
                </tab-navigation>
            </div>
            <div class="row main">
                <view-connection></view-connection>
                <main></main>
            </div>
        </div>
        `;
    
      }
}