// Public video reads of a TV sign-in go through the Guest session: the TV session answers
// /next in a layout youtubei.js cannot read (getInfo threw a TypeError) and an anonymous
// TV player answer names no video. Sending a chat message stays on the account session.
// SPDX-License-Identifier: GPL-3.0-or-later
import test from 'node:test';
import assert from 'node:assert/strict';
import {Log, Parser} from 'youtubei.js';
import {Library} from './library.mjs';
Log.setLevel(Log.Level.NONE);

const id='abcdefghijk';
const credentials={access_token:'synthetic-access',refresh_token:'synthetic-refresh',expiry_date:'2099-01-01T00:00:00.000Z',
  client:{client_id:'synthetic.apps.invalid',client_secret:'synthetic-secret'}};
const profiles=[{id:'saved',name:'saved',cookie:'',oauth:credentials}];
const chatResponse={continuationContents:{liveChatContinuation:{actions:[],
  continuations:[{timedContinuationData:{continuation:'synthetic-chat-next',timeoutMs:2000}}]}}};

// The TV session fails the way YouTube's TV layout makes youtubei.js fail; Guest answers.
function sessions(asked,sent=[]) {
  return async profile=>{
    const tv=!!profile.oauth;
    const actions={execute:async(path,args)=>{
      asked.push([profile.id,path]);
      if(path==='/live_chat/send_message'){sent.push([profile.id,args.text]);return [];}
      assert.equal(path,'live_chat/get_live_chat');
      return Parser.parseResponse(chatResponse);
    }};
    const info={basic_info:{id,title:'Synthetic title',author:'Synthetic channel',channel_id:'UC'+'a'.repeat(22),short_description:'Synthetic'},
      watch_next_feed:[],livechat:{continuation:'synthetic-chat'},actions,
      // As youtubei.js does: the chat sender is built on the actions of the object it is called on.
      getLiveChat(){const on=this.actions;return {sendMessage:async text=>on.execute('/live_chat/send_message',{text})};}};
    return {session:{logged_in:tv},actions,
      getInfo:async key=>{asked.push([profile.id,'getInfo',key]);if(tv)throw new TypeError("Cannot read properties of null (reading 'as')");return info;},
      getBasicInfo:async key=>{asked.push([profile.id,'getBasicInfo',key]);return tv?{basic_info:{}}:info;}};
  };
}

test('a TV sign-in reads the description and the details through the Guest session',async()=>{
  const asked=[];
  const library=new Library(sessions(asked),profiles);
  const description=await library.execute({action:'description',profile:'saved',id});
  assert.equal(description.title,'Synthetic title');
  const details=await library.execute({action:'video_details',profile:'saved',id});
  assert.equal(details.channel.name,'Synthetic channel');
  assert.deepEqual(asked,[['guest','getBasicInfo',id],['guest','getInfo',id]]);
});

test('a TV sign-in opens live chat through the Guest session and sends on its own session',async()=>{
  const asked=[],sent=[];
  const library=new Library(sessions(asked,sent),profiles);
  const chat=await library.execute({action:'live_chat',profile:'saved',id});
  assert.deepEqual(asked,[['guest','getInfo',id],['guest','live_chat/get_live_chat']]);
  await assert.rejects(library.execute({action:'chat_send',profile:'saved',id,cursor:chat.cursor,session:'intent',text:'Hello'}),
    {code:'chat_unconfirmed'});
  assert.deepEqual(sent,[['saved','Hello']]);
});
